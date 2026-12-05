# 强类型 FDCAN / CAN-FD 外设族（`OS_FAMILY_CAN`）设计规范

> **文档状态**：定稿设计规范（资深架构师评审团裁定，可直接实施）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17 / ADR-005）  
> **核心标识**：`OS_FAMILY_CAN = 15u`、错误域复用已有 `OS_DOMAIN_CAN = 2u`（`types.h` 已预留），启动阶段 `OS_INIT_LEVEL_BUS (30)`。

---

## 1. 定位、会话并发模型与传输边界

- **会话并发模型（对齐 DEC-3 与 `os_uart`）**：物理 CAN 控制器单会话独占（重复 `open` 返回 `OS_BUSY`），同句柄支持单任务 `read` + 多任务并发 `send` 全双工；上层协议栈（CANopen / J1939 / UDS）天然独占一条物理总线并负责业务 ID 路由，零内核 fan-out 二次拷贝。
- **零 DMA / 零 D-Cache 维护**：STM32H7 FDCAN 共享 Message RAM（`0x4000AC00`, 10 KB）位于 MPU Region 9（Device, Non-Cacheable），CPU 直接读写，零 DMA 通道消耗、零 Cache 同步。设备树默认 `TransportMode.Irq`（中断即时搬空硬件 RxFIFO0 至内核静态软件 RX 帧环），可选 `TransportMode.Poll`，不支持 `TransportMode.Dma`。

---

## 2. 公开 C API 规范（`<nuttx/typed/can.h>`）

- **全平台统一宏观契约**：
  - 零 `void*`、带代际号 32 位值句柄 `os_can`（强制 `_Static_assert(sizeof(os_can) == 4u)` 与 `OS_CAN_INVALID`）；
  - 强制标配 `os_can_open_path(const char *path, os_can *out)`，供未来 C# NativeAOT 通过 CSConfig 生成的 `Devices.g.cs` UTF-8 路径零胶水直调；
  - **`os_can_info`（静态波特率/滤波容量/能力快照）与 `os_can_state`（动态总线状态/TEC/REC/错误与帧统计）严格分家**，无无用 `bool open` 字段；
  - `os_can_set_listener` 的事件掩码参数统一用 **`uint32_t`**（C++ 兼容）；
  - 含阻塞收发/排空与 `abort`，故 `os_can_close(os_can can, os_deadline deadline)` 必带 `os_deadline`；
  - 统一参数顺序：`handle`, 输入参数..., 输出缓冲/指针..., `os_deadline`, 可选 `out_count`。
- **帧模型与收发语义**：
  - **统一 Classic CAN 2.0 + CAN-FD 强类型帧 `os_can_frame`**（精确 88 字节，`_Alignas(4) uint8_t data[64]`，携带单调 `timestamp_ns` 与硬件 SOF `hw_timestamp`，提供法定 FD DLC ↔ 字节长内联查表转换）；
  - 兼顾低栈与 5 Mbps 高吞吐：同时提供单帧 `os_can_read` 与批量 `os_can_read_batch`；`os_can_send` 入硬件 TxFIFO 即返回 + `os_can_drain` 等待在线发空；
  - **Bus-Off 安全铁律**：进入 Bus-Off 后不静默无限自恢复（避免故障节点拖垮工业总线），通过 `os_can_listener` / 返回码通知上层退避后显式调用 `os_can_recover_bus_off`。
- **C# NativeAOT 边界**：侵入式 ISR 监听器 `os_can_listener` **仅限 C 侧零阻塞唤醒信号量使用**；C# NativeAOT 托管侧统一通过 `os_can_open_path` + 同步阻塞 `os_can_read` / `os_can_read_batch` / `os_can_send` / `os_can_drain` + `CancellationToken -> os_can_abort()` 驱动总线收发与超时取消。

```c
#ifndef __INCLUDE_NUTTX_TYPED_CAN_H
#define __INCLUDE_NUTTX_TYPED_CAN_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_CAN_MAX_DATA_LEN     64u
#define OS_CAN_CLASSIC_MAX_LEN   8u
#define OS_CAN_STD_ID_MAX       UINT32_C(0x7FF)
#define OS_CAN_EXT_ID_MAX       UINT32_C(0x1FFFFFFF)
#define OS_CAN_FILTER_IDX_NONE  UINT8_C(0xFF)

typedef struct os_can
{
  uint32_t v;
} os_can;

_Static_assert(sizeof(os_can) == 4u, "os_can handle must be 4 bytes");
#define OS_CAN_INVALID ((os_can){ 0u })

typedef struct os_can_alias
{
  const char *name;
  bool        optional;
} os_can_alias;

typedef enum os_can_frame_flags
{
  OS_CAN_FRAME_NONE = 0u,
  OS_CAN_FRAME_EXT  = 1u << 0, /* 29-bit 扩展 ID */
  OS_CAN_FRAME_RTR  = 1u << 1, /* 远程帧（仅 Classic CAN 合法） */
  OS_CAN_FRAME_FD   = 1u << 2, /* CAN-FD 帧 */
  OS_CAN_FRAME_BRS  = 1u << 3, /* CAN-FD 数据段速率切换（须同时置 FD） */
  OS_CAN_FRAME_ESI  = 1u << 4  /* 错误状态指示 */
} os_can_frame_flags;

typedef struct os_can_frame
{
  uint64_t timestamp_ns;
  uint32_t id;
  uint32_t flags;        /* os_can_frame_flags */
  uint16_t hw_timestamp;
  uint8_t  len;          /* Classic 0..8; FD {0..8,12,16,20,24,32,48,64} */
  uint8_t  filter_idx;   /* 命中硬件滤波器下标，全局放行为 0xFF */
  _Alignas(4) uint8_t data[OS_CAN_MAX_DATA_LEN];
  uint8_t  reserved[4];
} os_can_frame;

_Static_assert(sizeof(os_can_frame) == 88u, "os_can_frame layout mismatch");

typedef enum os_can_mode
{
  OS_CAN_MODE_NORMAL            = 0u,
  OS_CAN_MODE_LISTEN_ONLY       = 1u,
  OS_CAN_MODE_INTERNAL_LOOPBACK = 2u,
  OS_CAN_MODE_EXTERNAL_LOOPBACK = 3u
} os_can_mode;

typedef enum os_can_id_type       { OS_CAN_ID_STD = 0u, OS_CAN_ID_EXT = 1u } os_can_id_type;
typedef enum os_can_filter_kind   { OS_CAN_FILTER_MASK = 0u, OS_CAN_FILTER_RANGE = 1u, OS_CAN_FILTER_DUAL = 2u } os_can_filter_kind;
typedef enum os_can_filter_action { OS_CAN_FILTER_ACCEPT = 0u, OS_CAN_FILTER_REJECT = 1u } os_can_filter_action;

typedef struct os_can_filter
{
  os_can_id_type       id_type;
  os_can_filter_kind   kind;
  os_can_filter_action action;
  uint32_t             id1;
  uint32_t             id2;
} os_can_filter;

typedef enum os_can_non_match_policy { OS_CAN_NON_MATCH_REJECT = 0u, OS_CAN_NON_MATCH_ACCEPT = 1u } os_can_non_match_policy;

typedef struct os_can_global_filter
{
  os_can_non_match_policy non_matching_std;
  os_can_non_match_policy non_matching_ext;
  bool                    reject_remote_std;
  bool                    reject_remote_ext;
} os_can_global_filter;

typedef enum os_can_bus_state
{
  OS_CAN_STATE_STOPPED       = 0u,
  OS_CAN_STATE_ERROR_ACTIVE  = 1u,
  OS_CAN_STATE_ERROR_WARNING = 2u,
  OS_CAN_STATE_ERROR_PASSIVE = 3u,
  OS_CAN_STATE_BUS_OFF       = 4u
} os_can_bus_state;

typedef enum os_can_lec
{
  OS_CAN_LEC_NONE = 0u, OS_CAN_LEC_STUFF = 1u, OS_CAN_LEC_FORM = 2u,
  OS_CAN_LEC_ACK  = 3u, OS_CAN_LEC_BIT1  = 4u, OS_CAN_LEC_BIT0 = 5u, OS_CAN_LEC_CRC = 6u
} os_can_lec;

typedef enum os_can_error_detail
{
  OS_CAN_ERR_NONE            = 0u,
  OS_CAN_ERR_BUS_OFF         = 1u,
  OS_CAN_ERR_LISTEN_ONLY     = 2u,
  OS_CAN_ERR_FD_UNSUPPORTED  = 3u,
  OS_CAN_ERR_INVALID_DLC     = 4u,
  OS_CAN_ERR_FILTER_CAPACITY = 5u,
  OS_CAN_ERR_PROTOCOL        = 6u,
  OS_CAN_ERR_RX_OVERRUN      = 7u
} os_can_error_detail;

/* 静态能力与配置快照 */
typedef struct os_can_info
{
  uint32_t nominal_bps;
  uint32_t data_bps;
  uint16_t std_filter_capacity;
  uint16_t ext_filter_capacity;
  uint8_t  max_payload_bytes;
  bool     fd_enabled;
  bool     brs_enabled;
} os_can_info;

/* 动态运行态、错误计数与吞吐统计 */
typedef struct os_can_state
{
  os_can_bus_state bus_state;
  os_can_mode      mode;
  uint8_t          tec;
  uint8_t          rec;
  os_can_lec       last_error_code;
  os_can_lec       data_last_error;
  uint8_t          tdc_value;
  uint64_t         rx_frames;
  uint64_t         tx_frames;
  uint32_t         rx_hw_overrun_count;
  uint32_t         rx_sw_drop_count;
  uint32_t         tx_abort_count;
  uint32_t         error_warning_count;
  uint32_t         error_passive_count;
  uint32_t         bus_off_count;
} os_can_state;

typedef enum os_can_event_mask
{
  OS_CAN_EV_RX_READY      = 1u << 0,
  OS_CAN_EV_TX_COMPLETE   = 1u << 1,
  OS_CAN_EV_ERROR_WARNING = 1u << 2,
  OS_CAN_EV_ERROR_PASSIVE = 1u << 3,
  OS_CAN_EV_BUS_OFF       = 1u << 4,
  OS_CAN_EV_RX_OVERRUN    = 1u << 5
} os_can_event_mask;

typedef struct os_can_listener
{
  void (*on_event)(struct os_can_listener *self, uint32_t events);
} os_can_listener;

/* 生命周期 */
os_result os_can_open(const os_can_alias *alias, os_can *out);
os_result os_can_open_path(const char *path, os_can *out);
os_result os_can_close(os_can can, os_deadline deadline);

/* 收发、排空与中止 */
os_result os_can_send(os_can can, const os_can_frame *frame, os_deadline deadline);
os_result os_can_drain(os_can can, os_deadline deadline);
os_result os_can_read(os_can can, os_can_frame *out_frame, os_deadline deadline);
os_result os_can_read_batch(os_can can, os_can_frame *out_frames, uint32_t max_frames,
                            os_deadline deadline, uint32_t *out_count);
os_result os_can_abort(os_can can);

/* 监听器、滤波器、诊断模式、恢复与观测 */
os_result os_can_set_listener(os_can can, os_can_listener *listener, uint32_t event_mask);
os_result os_can_set_filters(os_can can, const os_can_filter *filters, uint32_t count,
                             const os_can_global_filter *global_policy);
os_result os_can_set_mode(os_can can, os_can_mode mode);
os_result os_can_recover_bus_off(os_can can, os_deadline deadline);
os_result os_can_get_info(os_can can, os_can_info *out);
os_result os_can_get_state(os_can can, os_can_state *out);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_CAN_H */
```

---

## 3. STM32H723 FDCAN1/2/3 硅级铁律与 8 大已知 HAL/硬件坑点

### 3.1 10 KB 共享 Message RAM（`0x4000AC00`）构建期自动分区
- `FDCAN1 / FDCAN2 / FDCAN3` 共享一块 10 KB（2560 × 32-bit word）Message RAM；ST HAL `Init.MessageRAMOffset` 单位为 **word**。
- **字长**：StdFilter = 1W，ExtFilter = 2W，RxFIFO/TxFIFO 槽位 = `2W + payload/4`（8B = 4W，64B = 18W）。
- **Host 构建期自动紧致排布**：按 `FDCAN1 → FDCAN2 → FDCAN3` 自动计算无重叠 `MessageRAMOffset` 并强校验 **`sum(words) <= 2559`**（规避 ST HAL 末尾 1-word 越界 bug）；固件 `probe()` 再次校验不可信 DTB 区间互不重叠。
- 典型配额：V1.3 双路 64B 全速（每路 `32 Std + 16 Ext + 32 RxFIFO0 + 16 TxFIFO = 928 W`）合计 **1856 W / 2559 W（72.5%）**；三路 64B 亦可在 2520 W 内装下。

### 3.2 核时钟黄金方案：`PLL2Q = 5` → 精确 `80.000 MHz`（0.00% 误差！）
- 现有 V1.3 `PLL2 VCO = 400.000 MHz`（`HSE 8 MHz / 4 * 200`），已有 `Pll2R = 2 (200 MHz SDMMC2)`、规划 `Pll2P = 8 (50 MHz ADC)`；
- 仅增设 **`Pll2Q = 5`（精确 `80.000 MHz` ≤ 100 MHz 上限）** + `FdcanSource = FdcanClockSource.Pll2Q`，对所有已有外设零影响，且 **125k / 250k / 500k / 1M 仲裁段与 1M / 2M / 4M / 5M 数据段全部 0.00% 波特率误差**（5 Mbps 下仍有 16 TQ/bit 与 12.5 ns TDC 精度，远胜 40 MHz 的 8 TQ/bit）。

### 3.3 必须规避的 8 大 STM32H7 / ST HAL 硅坑
1. **三实例共享单一 RCC 复位位（`RCC_APB1HRSTR_FDCANRST`）**：单实例 `close/recover` **严禁触发外设总线复位**，否则会瞬间抹杀另外两路正在运行的 FDCAN 与整块 10 KB Message RAM！
2. **ST HAL `FDCAN_CalcultateRamBlockAddresses` 末尾 1-word Off-by-One Bug**（`stm32h7xx_hal_fdcan.c:6161`）：硬上限设为 **2559 words**。
3. **ST HAL `FDCAN_RX_FIFO_OVERWRITE` 读索引未取模越界 Bug**（`L2982-2990`）：强制使用 **`FDCAN_RX_FIFO_BLOCKING`** 并由中断即时排空至软件环。
4. **ST HAL `HAL_FDCAN_GetRxMessage` Classic CAN `DLC > 8` 越界读 Bug**（`L3093`）：接收按 `os_can_dlc_to_len(dlc, is_fd)` 钳位读取。
5. **ST HAL `HAL_FDCAN_Init` `TXBC.TFQM` 粘滞位 Bug**（`L540`）：初始化前显式清 `TXBC.TFQM`；默认强制 `TX_FIFO` 保证 ISO-TP/CANopen 顺序性（`board.cs` 可选 `PriorityQueue`）。
6. **Bus-Off 后 `HAL_FDCAN_Start` 状态机拒执行**：必须先 `AbortTxRequest(all)` → `HAL_FDCAN_Stop` → `HAL_FDCAN_Start`。
7. **数据段 ≥ 2 Mbps 必开 TDC（发送延迟补偿）**：Host 求解器强制约束 **`DataPrescaler <= 2`**，自动计算 `TDCO = DTSEG1 * DBRP ≤ 127` 并在 `Start` 前开启 TDC。
8. **显式开启 ISO 11898-1 模式（`HAL_FDCAN_EnableISOMode`）**；单中断线策略（`ILS = 0` 统一路由到 `IT0`），每实例仅占 1 个 NVIC 向量且零跨线锁竞争。

---

## 4. `board.cs` 示例与 Host 构建期校验

```csharp
// H723ClockPlan 增配 Pll2Q = 5 -> 精确 80.000 MHz，FdcanSource = FdcanClockSource.Pll2Q
Stm32H7Fdcan.Create(
    "can0", H723, ClockPlan, H723.FDCAN1,
    tx: H723.PB9, rx: H723.PB8,
    nominalBps: 500_000, dataBps: 5_000_000,
    nominalSamplePointPermille: 800, dataSamplePointPermille: 750,
    maxPayloadBytes: 64,
    stdFilters: 32, extFilters: 16,
    hwRxFifo0Depth: 32, hwTxFifoDepth: 16, swRxRingFrames: 64,
    mode: CanMode.Normal, txMode: CanTxMode.Fifo, isoMode: true,
    nvicPriority: 8),

Stm32H7Fdcan.Create(
    "can1", H723, ClockPlan, H723.FDCAN2,
    tx: H723.PB13, rx: H723.PB12,
    nominalBps: 500_000, dataBps: 5_000_000,
    maxPayloadBytes: 64,
    stdFilters: 32, extFilters: 16,
    hwRxFifo0Depth: 32, hwTxFifoDepth: 16, swRxRingFrames: 64),
```

**Host 构建期校验**：`Stm32H7FdcanBitTimingSolver`（仲裁误差 ≤ 0.5%、采样点 75%–87.5%、`dataBps >= nominalBps`、≥2 Mbps 强制 `DBRP <= 2` 与 `TDCO <= 127`）、跨实例共享 Message RAM 自动排布且 `<= 2559 words`、`FDCAN1/2/3` 引脚 AF9/AF5/AF2 与冲突校验、`FdcanSource` 跨衍生板一致性、`fdcanKerHz <= 100 MHz`。

---

## 5. V1.3 原理图实板硬件与双机对测方案

| 通道 | MCU 引脚 | 板载收发器 | 供电与 `S` 脚 | 120 Ω 终端跳帽 | 外接 DB9 端子 |
| --- | --- | --- | --- | --- | --- |
| **`CAN0`** (`FDCAN1`) | `PB9` (TX, AF9) / `PB8` (RX, AF9) | **`U11` `TJA1051T/3`**（5 Mbps CAN-FD） | `+5V` VCC + `+3.3V` VIO；`S` 脚硬接地（常 Normal） | `R58 (120 Ω)` + **`H8`** | **`U4`**：Pin7=`CAN0_H`, Pin2=`CAN0_L`, Pin3/6=`GND` |
| **`CAN1`** (`FDCAN2`) | `PB13` (TX, AF9) / `PB12` (RX, AF9) | **`U12` `TJA1051T/3`**（5 Mbps CAN-FD） | `+5V` VCC + `+3.3V` VIO；`S` 脚硬接地 | `R63 (120 Ω)` + **`H7`** | **`U6`**：Pin7=`CAN1_H`, Pin2=`CAN1_L`；**且 `U4` 同步引出 Pin8=`CAN1_H`, Pin1=`CAN1_L`！** |
| **`FDCAN3`**（扩展） | `PG9` (TX, AF2) / `PG10` (RX, AF2) | 无板载芯片 | 排针 3.3V（注：`PF6/7` 复用 `U13 OCTOSPI1`，推荐用完全空闲的 `PG9/PG10` `H2.4/H2.5`） | — | `H2.4` / `H2.5` |

- **0 仪器双路对测接线**：保证 `+5V` 正常供电（收发器需 5V 轨）→ 插上 **`H7`、`H8`** 两个 120 Ω 跳帽 → 用 2 根短杜邦线直连 `U4.Pin7 ↔ U4.Pin8`（`CAN0_H ↔ CAN1_H`）与 `U4.Pin2 ↔ U4.Pin1`（`CAN0_L ↔ CAN1_L`），即可零外部设备实测：
  1. `InternalLoopback` 免线自测；
  2. Classic CAN 500 kbps 双向 11/29-bit + RTR 对测；
  3. **CAN-FD 500k/2M 与 1M/5M BRS 64B 万帧压测**（并观测 `tdc_value`）；
  4. 动态硬件滤波（Mask/Range/Dual/Reject）+ `ListenOnly` 静默验证 + 短接诱发 `Bus-Off` 与显式 `os_can_recover_bus_off` 恢复 + 双实例关一留一隔离验证。

---

## 6. 已拍板架构决策（Locked Decisions）

1. **单会话独占全双工**：锁定每条物理 CAN 总线单会话独占（重复 `open` 返回 `OS_BUSY`），同句柄支持多任务并发 `send` + 单任务 `read` 全双工，零内核 fan-out 二次拷贝。
2. **`os_can_send` 入 TxFIFO + `os_can_drain`**：锁定 `os_can_send` 写入硬件 TxFIFO 即返回，配合 `os_can_drain(can, deadline)` 等待在线发送完全排空（与 `os_uart_send/drain` 语义完全对齐）。
3. **Host 构建期静态求解波特率**：锁定由 `board.cs` 配合 `PLL2Q = 80 MHz` 静态求解 0.00% 误差仲裁/数据位时序与 TDC，一期不开放运行期 `os_can_set_bitrate`。
4. **统一 `IT0` 单中断线**：锁定 `ILS = 0` 全部事件路由至 `IT0` 单中断线，每实例仅占 1 个 NVIC 向量且杜绝跨线锁竞争。
5. **显式 Bus-Off 恢复**：锁定必须由应用退避后显式调用 `os_can_recover_bus_off(can, deadline)`，禁止静默无限自恢复。
