# 强类型 I2C 外设族（`OS_FAMILY_I2C`）设计规范

> **文档状态**：定稿设计规范（资深架构师评审团裁定，可直接实施）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-3 / DEC-12 / ADR-005）  
> **核心标识**：`OS_FAMILY_I2C = 3u`（`types.h` 已预留）、`OS_DOMAIN_I2C = 4u`（已预留），启动阶段 `OS_INIT_LEVEL_BUS (30)`。

---

## 1. 定位与会话并发模型

### 1.1 与 `OS_FAMILY_SPI` 对称的共享主控总线模型
- **物理总线节点（Stage 30）**：`Stm32H7I2c` 对应一条物理 I2C 总线，天然支持**多个从机会话并发打开**（如最多 8 个），底层按事务 FIFO 互斥仲裁，同 7-bit `addr` 重复打开返回 `OS_BUSY`。
- **片外器件解耦（Stage 40，Gate 3）**：标准 I2C 器件（如 `AT24Cxx` EEPROM 归属 `OS_FAMILY_MTD`、RTC 归属 `OS_FAMILY_RTC`、传感器包）挂接为 `Parent = II2cBus` 的芯片无关器件节点，内部调用 `os_i2c_open_device(dev->parent, &slave_cfg, &i2c)`，业务应用通过器件别名（如 `OS_ALIAS_EEPROM`）访问，完全与芯片、总线号、从机地址解耦。
- **裸总线访问/诊断**：通用/定制外设通过总线别名 + 从机配置 `os_i2c_open(OS_ALIAS_I2C_EXT, &slave_cfg, &i2c)` 打开，一期不额外引入裸从机别名节点。

### 1.2 单一标称总线速率与一期 Delete-First 边界
- **单总线单一标称速率（砍掉运行期动态降速）**：I2C 无片选线，所有从机共享 SCL/SDA；每条总线在 `board.cs` 声明唯一的标称速率（如 `100k / 400k / 1M`），Host 构建期按该速率求解 **1 份精确 `TIMINGR`**，并强制校验挂接在该总线下的所有片外器件满足 `device.MaxHz >= bus.SpeedHz`。一期删去 `slave_cfg.max_hz` 与运行期切换 `TIMINGR` 的动态降速分支，保持控制器零模式切换开销。
- **一期仅支持 7-bit 寻址（零无实测死代码）**：删去 10-bit 寻址枚举 `os_i2c_addr_mode` 及后端 `OS_I2C_STEP_RESTART_10`；`os_i2c_slave_config.addr` 保留 `uint16_t` 16-bit 宽度以无损兼容未来扩展。

---

## 2. 公开 C API 规范（`<nuttx/typed/i2c.h>`）

- **全平台统一宏观契约**：
  - 零 `void*`、带代际号值句柄 `os_i2c`（强制 `_Static_assert(sizeof(os_i2c) == 4u)` 与 `OS_I2C_INVALID`）；
  - 强制标配 `os_i2c_open_path(const char *path, const os_i2c_slave_config *slave, os_i2c *out)`，供未来 C# NativeAOT 通过 CSConfig 生成的 `Devices.g.cs` UTF-8 路径零胶水直调；
  - **`os_i2c_info`（静态 `speed_hz` / `addr` / `auto_recover`）与 `os_i2c_state`（动态计数与 `bus_busy`）严格分家**，无无用 `bool open` 字段；
  - 含阻塞 I/O 与 `abort`，故 `os_i2c_close(os_i2c i2c, os_deadline deadline)` 必带 `os_deadline`；
  - 统一参数顺序：`handle`, 输入参数..., 输出缓冲/指针..., `os_deadline`。
- **事务原语与细粒度错误**：原生提供 `probe`、`write`、`read`、`write_read`（Combined Repeated-START，覆盖 99% 寄存器读）以及支持 `OS_I2C_MSG_NO_START`（零拷贝拼接 `[2B 偏移]+[64B 页数据]`）的通用 `transfer`；细粒度错误码编码在 8 字节 `os_result.detail`（`OS_DOMAIN_I2C`），精准区分 `NACK_ADDR`（从机离线/EEPROM 写忙）与 `NACK_DATA`。
- **C# NativeAOT 边界**：I2C 为纯同步阻塞事务模型，无侵入式 ISR 监听器；C# NativeAOT 统一通过 `os_i2c_open_path` + 同步阻塞 `read`/`write`/`write_read`/`transfer` + `CancellationToken -> os_i2c_abort()` 访问，零回调封送开销。

```c
#ifndef __INCLUDE_NUTTX_TYPED_I2C_H
#define __INCLUDE_NUTTX_TYPED_I2C_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_i2c
{
  uint32_t v;
} os_i2c;

_Static_assert(sizeof(os_i2c) == 4u, "os_i2c handle must be 4 bytes");
#define OS_I2C_INVALID ((os_i2c){ 0u })

typedef struct os_i2c_alias
{
  const char *name;
  bool        optional;
} os_i2c_alias;

typedef struct os_i2c_slave_config
{
  uint16_t addr; /* 7-bit 从机地址 0x08..0x77（未左移；保留 16-bit 宽无损兼容未来扩展） */
} os_i2c_slave_config;

typedef enum os_i2c_msg_dir
{
  OS_I2C_DIR_WRITE = 0u,
  OS_I2C_DIR_READ  = 1u
} os_i2c_msg_dir;

typedef enum os_i2c_msg_flags
{
  OS_I2C_MSG_NONE     = 0u,
  OS_I2C_MSG_NO_START = 1u << 0, /* 续接前一段同方向数据，不发 Repeated-START */
  OS_I2C_MSG_STOP     = 1u << 1  /* 显式要求本段后发 STOP（末段默认发 STOP） */
} os_i2c_msg_flags;

typedef struct os_i2c_msg
{
  os_i2c_msg_dir dir;
  uint32_t       flags;
  const uint8_t *tx_buf;
  uint8_t       *rx_buf;
  uint32_t       len;
} os_i2c_msg;

typedef enum os_i2c_error_detail
{
  OS_I2C_ERR_NONE                  = 0u,
  OS_I2C_ERR_NACK_ADDR             = 1u, /* 地址相位 NACK（离线 / EEPROM 写忙） */
  OS_I2C_ERR_NACK_DATA             = 2u, /* 数据相位 NACK */
  OS_I2C_ERR_ARBITRATION_LOST      = 3u, /* ARLO */
  OS_I2C_ERR_BUS_ERROR             = 4u, /* BERR */
  OS_I2C_ERR_OVERRUN               = 5u, /* OVR */
  OS_I2C_ERR_BUS_STUCK             = 6u, /* SDA/SCL 死锁拉低 */
  OS_I2C_ERR_CLOCK_STRETCH_TIMEOUT = 7u,
  OS_I2C_ERR_DMA                   = 8u
} os_i2c_error_detail;

static inline os_i2c_error_detail os_i2c_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_I2C
             ? (os_i2c_error_detail)res.detail
             : OS_I2C_ERR_NONE;
}

/* 静态总线与从机配置快照 */
typedef struct os_i2c_info
{
  uint32_t speed_hz;
  uint16_t addr;
  bool     auto_recover;
} os_i2c_info;

/* 动态运行态计数与总线忙状态 */
typedef struct os_i2c_state
{
  uint32_t tx_count;
  uint32_t nack_addr_count;
  uint32_t nack_data_count;
  uint32_t arlo_count;
  uint32_t berr_count;
  uint32_t timeout_count;
  uint32_t recover_count;
  bool     bus_busy;
} os_i2c_state;

/* 生命周期 */
os_result os_i2c_open(const os_i2c_alias *alias, const os_i2c_slave_config *slave, os_i2c *out);
os_result os_i2c_open_path(const char *path, const os_i2c_slave_config *slave, os_i2c *out);
os_result os_i2c_open_device(const struct os_device_desc *bus_dev,
                             const os_i2c_slave_config *slave,
                             os_i2c *out);
os_result os_i2c_close(os_i2c i2c, os_deadline deadline);

/* 事务接口 */
os_result os_i2c_probe(os_i2c i2c, os_deadline deadline);
os_result os_i2c_write(os_i2c i2c, const uint8_t *tx_buf, uint32_t len, os_deadline deadline);
os_result os_i2c_read(os_i2c i2c, uint8_t *rx_buf, uint32_t len, os_deadline deadline);
os_result os_i2c_write_read(os_i2c i2c,
                            const uint8_t *tx_buf, uint32_t tx_len,
                            uint8_t *rx_buf, uint32_t rx_len,
                            os_deadline deadline);
os_result os_i2c_transfer(os_i2c i2c, const os_i2c_msg *msgs, uint32_t msg_count, os_deadline deadline);

/* 恢复、控制与观测 */
os_result os_i2c_recover_bus(os_i2c i2c, os_deadline deadline);
os_result os_i2c_abort(os_i2c i2c);
os_result os_i2c_get_info(os_i2c i2c, os_i2c_info *out);
os_result os_i2c_get_state(os_i2c i2c, os_i2c_state *out);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_I2C_H */
```

---

## 3. ADR-005 三态分流与 9-Clock 总线恢复

### 3.1 `Dma` 模式短包快径修正：优先借道 `step_irq` 而非盲目 `Poll`
I2C @ 100 kHz 单字节需 90 µs（16 B 即 1.44 ms），若盲目仿照 SPI 对 ≤16 B 走 `Poll` 会长时间占用当前线程 CPU。因此：
- **`TransportMode.Poll`**：全程 `step_poll`（显式选择，文档披露 CPU 占用）；
- **`TransportMode.Irq`**（中低速 I2C 推荐默认）：全程 `step_irq`（零 DMA 通道消耗、任意用户缓冲零 Cache/Bounce 开销、线程全程阻塞让出 CPU）；
- **`TransportMode.Dma`**：`len <= 16 B`（`OS_I2C_DMA_MIN_BYTES = 16`）或 0 字节探测优先自动借道 **`step_irq`**（零 DMA/Cache 开销且不空转 CPU），仅当 `step_irq == NULL` 时回退 `step_poll`；`len > 16 B` 走内核全托管 `os_dma_stream_init_tx/rx` + `step_dma`。

### 3.2 9-Clock 总线死锁恢复（UM10204 §3.1.16）
- 持有总线事务锁 → 关 `PE` 停 DMA → 复用 `stm32h7_gpio_reconfigure_claimed_pin` 将 SCL/SDA 切为 `OUTPUT_OD`（先置高释放）→ 若 SDA 为低则以 ≤100 kHz 最多发 **9 个 SCL 脉冲**（每拍检测到 SDA 变高即早退）→ 发完整 STOP 序列 → 切回 `AF_OD` 并对 I2C 外设执行 APB 软复位与 `HAL_I2C_Init`。
- **自动恢复安全铁律**：`first_open` 或事务尚未发包前遇 `BUSY` 卡死可自动恢复；**事务进行中**超时/仲裁失败/取消时，仅恢复总线回干净 IDLE 状态，**绝不静默重放非幂等写事务**，如实返回错误码给上层决定是否重试。

---

## 4. STM32H723 硅级坑点与后端契约（`<nuttx/typed/backend/i2c.h>`）

1. **`CR2.NBYTES` 255 字节上限与 `RELOAD` 接力**：
   - **禁止将 `os_family_dma_caps.max_step_bytes` 设为 255**（非 32B Cache Line 倍数会破坏零拷贝）；
   - `max_step_bytes = 65535u`，芯片后端 `step_dma` 对整段仅启 1 次 DMA，I2C 侧每满 255 B 在 `EV` 中断的 `ISR.TCR` 里无缝更新下一片 `NBYTES` 与 `RELOAD/AUTOEND/SOFTEND`；
   - 跨 `os_dma_stream` 分片或 `OS_I2C_MSG_NO_START` 续传时，前序步带 `OS_I2C_STEP_RELOAD`、后续步不带 `OS_I2C_STEP_START`，从机看到完全连续的一帧；
   - 终止条件：发 STOP 步必须等 **DMA TC + `ISR.STOPF`**，发 Repeated-START 前步等 **DMA TC + `ISR.TC`**，不能只等 DMA TC。
2. **Host 构建期精确求解单份 `I2C_TIMINGR`（零魔数）**：
   - 新增 `Stm32H7I2cTimingSolver` 按 RM0468 §51.4.10 / AN4235 枚举 `PRESC = 0..15`，根据核时钟、总线唯一标称速率 `speedHz`、`riseTimeNs`/`fallTimeNs`、模拟/数字滤波计算唯一精确的 `TIMINGR`（无解时编译期直接报错）。
3. **STM32H723 实例与时钟/DMA 分域**：
   - `I2C1/2/3/5` 在 D2 APB1L（共享 `RCC_D2CCIP2R.I2C1235SEL`，走 DMAMUX1 DMA1/2），默认核时钟锁定为 **`HSI (64 MHz)`**（与 APB 分频解耦、`TIMINGR` 精度高且随时可用，仍开放 `D2PCLK1 / PLL3R / CSI` 选择）；
   - **`I2C4` 在 D3 APB4**（独立 `I2C4SEL`，**仅能走 DMAMUX2 BDMA 访问 D3 SRAM4 `0x38000000`**）：一期对 `I2C4` 开放 `Poll`/`Irq`，Host 拦截 `I2C4 + Dma`（`OSCFG_DMA_DOMAIN`），待后续统一落地 `stm32h7_bdma` + `D3_SRAM4` 后与 `ADC3`/`SPI6` 一并解锁。
   - `I2C1..5` 双中断（`EV` + `ER`）已由 `boot.c` 原生多 IRQ 资源支持，设相同优先级并共用 `port->lock`。
4. **`NACKF` 后冲刷 `TXDR`**：写事务收 `NACKF` 时必须置位 `ISR.TXE = 1` 冲掉残留在 `TXDR` 里的未发字节，防止下次传输发出脏首字节。
5. **FM+ (1 MHz) 驱动脚约束**：仅 `FT_f` 引脚支持 20 mA FM+，且需操作 `SYSCFG_PMCR_I2Cx_FMP`（及 PB6..9 对应位），Host 构建期校验引脚能力。

---

## 5. `board.cs` 示例与 Host 物理校验

```csharp
var i2c3 = Stm32H7I2c.Create(
    "i2c3", H723, ClockPlan, H723.I2C3,
    scl: H723.PA8, sda: H723.PC9,
    speedHz: 400_000,
    pullUp: I2cPullUp.External,
    riseTimeNs: 100, fallTimeNs: 20,
    transport: TransportMode.Dma,
    rxDma: H723.DMA1.Stream4, txDma: H723.DMA1.Stream5,
    autoRecover: true);

var eeprom0 = At24cxx.Create(
    "eeprom0", bus: i2c3, addr: 0x50,
    model: At24cxxModel.AT24C256, maxHz: 400_000);
```

**Host 构建期校验**：引脚 AF 复用与独占、强制开漏（`InternalWeak` 上拉禁止 `>100 kHz`）、FM+ `FT_f` 引脚检查、7-bit 保留地址（`0x00..0x07`/`0x78..0x7F`）与同总线地址冲突（`ResourceKey("i2c-addr", ...)`）、子器件 `MaxHz >= Bus.SpeedHz`、单份 `TIMINGR` 可解性、DMA 域合法性、NVIC 优先级 `[8, 15]`。

---

## 6. V1.3 原理图实板可测点

- **板载 I2C 器件**：V1.3 无板载 I2C 芯片；
- **100% 空闲排针 I2C 通道**：
  - **`I2C3`（首选主通道）**：`PA8`（`H1.9`, SCL）+ `PC9`（`H4.4`, SDA），D2 APB1 + DMA1/2，零冲突；
  - **`I2C5`（第二并发实例，H723 独有）**：`PC11`（`H3.5`, SCL）+ `PC10`（`H4.5`, SDA），未开 USART3 时 100% 空闲，可同 ELF 实测双 I2C 并发隔离；
  - 就近供电：`H6.1..5 = GND`，`H6.6..10 = +3.3V`；
  - **推荐夹具**：外接 DS3231 + AT24C32 二合一模块，一次性验证多从机并发、`write_read` Repeated-START、`NO_START` 页写、>255 B `RELOAD` DMA 读（含 DTCM Bounce）、`NACK_ADDR` 细分类与拉低 SDA 9-clock 恢复。
- **不可用通道（已冲突）**：`I2C1`（`PB6/8/9` 被 SDRAM/FDCAN1 占用）、`I2C2`（`PB11` 被 RMII 占用，`PF0/1` 被 SDRAM 占用）、`I2C4`（无空闲 SCL）。

---

## 7. 已拍板架构决策（Locked Decisions）

1. **SPI 对称总线模型**：锁定与 `OS_FAMILY_SPI` 对称的共享主控总线模型（多从机多会话 + 事务级 FIFO 仲裁），标准片外器件走 `II2cBus` 子节点并绑定业务族别名，一期不增加裸从机别名节点。
2. **一期仅 7-bit 寻址**：砍掉 10-bit 寻址枚举（`os_i2c_addr_mode`）与 `OS_I2C_STEP_RESTART_10`，`os_i2c_slave_config.addr` 保持 `uint16_t` 16-bit 宽无损兼容未来，杜绝无实测死代码。
3. **单总线静态单速**：砍掉运行期动态降速切 `TIMINGR` 与 `slave_cfg.max_hz`；每条总线按 `board.cs` 唯一标称速率运行，Host 只算 1 份精确 `TIMINGR` 并静态强校验 `device.MaxHz >= bus.SpeedHz`。
4. **`Dma` 模式短包快径**：锁定 `OS_I2C_DMA_MIN_BYTES = 16`，短包自动借道 `step_irq`（零 DMA/Cache 开销且不空转 CPU）。
5. **H723 `I2C1235` 默认核时钟**：锁定默认 **`HSI (64 MHz)`**（与 APB 分频解耦、精度高、随时可用），同时支持通过时钟方案切换 `D2PCLK1 / PLL3R / CSI`。
6. **`I2C4` BDMA 节奏**：一期开放 `Poll/Irq`，`Dma` 留待统一 `stm32h7_bdma` + `D3_SRAM4` 切片与 `ADC3`/`SPI6` 同步解锁。
