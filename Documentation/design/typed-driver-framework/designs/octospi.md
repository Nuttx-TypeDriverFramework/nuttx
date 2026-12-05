# STM32H7 OCTOSPI1 Quad-SPI NOR Flash 与 XIP（`OS_FAMILY_MTD`）设计规范

> **文档状态**：定稿设计规范（资深架构师评审定稿，可直接实施）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)、[designs/memory-manager.md](memory-manager.md)（`os_dma_update_window_policy` 原地刷新）与 [designs/bdma-memory.md](bdma-memory.md)（共享 I/O 补偿）  
> **核心标识**：直接复用已有 **`OS_FAMILY_MTD = 4u`**（错误域 `OS_DOMAIN_STORAGE = 11u`，启动阶段 Stage 30 `OS_INIT_LEVEL_BUS`），不造重复家族；通过 `IMemoryWindowContributor` 自动贡献 `0x90000000` 64 MB 外部内存窗口（与 `Stm32H7FmcSdram` 一脉相承）。

---

## 1. 定位与架构原则：复用 `OS_FAMILY_MTD` + 自动内存窗口贡献

### 1.1 为什么不新建 `OS_FAMILY_OSPI`
- OCTOSPI1 挂接的 `U13 W25Q512JVEIQ`（64 MB Quad-SPI NOR Flash）本质上是**无内部 FTL、按扇区擦除、按页编程的裸 NOR Flash**，业务语义与 SPI `W25Qxx` 完全一致，均归属 `OS_FAMILY_MTD = 4u`；
- 在衍生板切换场景下（Gate 1），同一业务别名（如 `OS_ALIAS_STORAGE` / `OS_ALIAS_OSPI_FLASH`）可无缝在 SPI NOR 与 OCTOSPI1 NOR 之间切换，常规读写擦除代码零改动；需要零拷贝直读或 C# NativeAOT 代码/只读资源 XIP 时，检测 `info.caps & OS_MTD_CAP_XIP` 并调用对称的 `os_mtd_xip_enter / exit` 即可。

### 1.2 节点分层与 `IMemoryWindowContributor`
- **节点设计**：采用 `Stm32H7OspiFlash`（`OS_FAMILY_MTD`, Stage 30）配合强类型 NOR 颗粒参数描述符 `OspiNorProfile`（内置静态模板 `OspiNorProfile.W25Q512JV`，同时允许板子作者直填其他 Quad/Octal NOR 的 JEDEC ID、容量、扇区/页大小、4-Byte 命令与 Dummy 周期），**与 `Stm32H7FmcSdram` 直填颗粒几何与时序参数的设计哲学 100% 一脉相承**。
- **自动贡献 `/memory-windows`（Delete-First 消除手工重复）**：
  - `Stm32H7OspiFlashNode` 实现 `IMemoryWindowContributor` 与 `IStm32H7ClockConsumer`；
  - 自动贡献 `OCTOSPI1` 窗口（`cpu_base = 0x90000000`, `dma_base = 0x90000000`, `size = 64 MB`, `master_mask = 1ULL << MDMA`, 初始实况由 MPU R0 守卫为 `OS_MEMORY_ACCESS_NONE`，进入 XIP 后动态升为 `ReadExecute + WriteThrough`）；
  - 实施完成后**直接删除 `board.cs` 中手工硬编码的 `ExternalMemoryWindows["OCTOSPI1"]` 条目**。

---

## 2. 公开 C API 极简演进（`<nuttx/typed/mtd.h>`）

在保持既有 `os_mtd_open / open_path / close / get_info / read / write / erase` 零破坏的前提下，做最小正交演进并补齐宏观宪法约束：

```c
/* <nuttx/typed/mtd.h> 增量定义 */
_Static_assert(sizeof(os_mtd) == 4u, "os_mtd handle must be 4 bytes");
#define OS_MTD_INVALID ((os_mtd){ 0u })

typedef enum os_mtd_caps
{
  OS_MTD_CAP_NONE = 0u,
  OS_MTD_CAP_XIP  = 1u << 0  /* 支持内存映射只读直读 / 就地执行 */
} os_mtd_caps;

typedef struct os_mtd_info
{
  uint64_t  total_bytes;
  uint32_t  erase_size;
  uint32_t  page_size;
  uint32_t  jedec_id;
  uintptr_t xip_base;        /* 非 XIP 设备为 0；OCTOSPI1 为 0x90000000 */
  uint32_t  caps;            /* os_mtd_caps 位掩码 */
} os_mtd_info;

typedef struct os_mtd_xip_view
{
  const uint8_t *base;       /* CPU 可直读映射基址 */
  uintptr_t      bus_addr;   /* 总线物理基址 */
  uint64_t       size_bytes; /* 映射窗口大小 */
  bool           executable; /* MPU 是否允许取指执行 */
} os_mtd_xip_view;

/* 显式进入 / 退出内存映射 XIP 模式（不支持的后端返回 OS_UNSUPPORTED） */
os_result os_mtd_xip_enter(os_mtd mtd,
                           os_mtd_xip_view *out,
                           os_deadline deadline);
os_result os_mtd_xip_exit(os_mtd mtd);
```

- **后端契约增量（`<nuttx/typed/backend/mtd.h>`）**：在 `os_mtd_backend_ops` 末尾新增可选 `xip_enter` 与 `xip_exit` 函数指针（SPI `W25Qxx` 留 `NULL`，族层统一返回 `OS_UNSUPPORTED`）。

---

## 3. 严格 XIP 状态机与 Cortex-M7 MPU / Cache 安全契约

### 3.1 族层仲裁规则（绝不静默切模式、不入等待队列、先排空再退 XIP）
1. **立即拒绝对立操作（不入等待队列）**：`os_mtd_port` 在设备锁保护下维护 `bool xip_active` 与在途计数 `uint32_t active_ops`。
   - 只要 `xip_active == true`，任何 `os_mtd_read` / `os_mtd_write` / `os_mtd_erase` 在入口查状态后**立即返回 `OS_BUSY`（绝不排队挂起等待，更绝不静默退出 XIP 破坏正在引用的 `0x90000000` 指针或指令流）**；
   - `os_mtd_xip_enter()` 在 `xip_active == true` 时返回 `OS_BUSY`；若有正在执行的 Indirect `active_ops > 0`，则在 `deadline` 内等待其排空后再置 `xip_active = true` 并调用后端 `xip_enter`；
   - `os_mtd_xip_exit()` 在 `xip_active == false` 时幂等返回 `OS_OK`。
2. **`os_mtd_close(mtd, deadline)` 严格排空再退出**：
   - 先标记关闭态阻断新请求，在 `deadline` 内**等待所有在途 `active_ops` 彻底排空**；
   - 随后若 `xip_active == true`，自动执行 `xip_exit()` 恢复安全 Indirect 模式并关闭 MPU Region 12，防止句柄关闭后永久锁死 Flash 写入或留下裸露映射窗。

### 3.2 Cortex-M7 投机预取防死锁顺序与原地拓扑刷新（MPU Region 12 铁律）
STM32H723 启动时 `stm32h7_start.c` 的 **MPU Region 0** 将 `0x90000000` 守卫为 `No-Access + XN=1`，阻断 Indirect 期间的 Cortex-M7 投机预取。扩展 `stm32h7_start.c` 支持 **MPU Region 12**（`0x90000000`, `1 MB..256 MB`）并与 `stm32h7_memory_refresh_window()`（底层调用 `os_dma_update_window_policy()` 原地刷新，**零拓扑切换、绝不因在途 DMA Bounce 返 `OS_BUSY`**）联动：

| 阶段 | 强制执行顺序（禁止颠倒！） | 硬件与拓扑安全理由 |
| --- | --- | --- |
| **启动初始 / Indirect 态** | R12 保持关闭（落回 R0 `NO_ACCESS + XN=1`）；内核拓扑窗口同步为 **`access = OS_MEMORY_ACCESS_NONE`**, `cache_policy = NONE`。 | 阻止 CPU 投机预取，同时在软件拓扑层禁止任何 MDMA/DMA 误映射未启用的 XIP 窗口。 |
| **进入 XIP** (`xip_enter`) | 1. 轮询 Flash SR1 确认 `WIP == 0`；<br>2. 通过 `HAL_OSPI_Command` + `HAL_OSPI_MemoryMapped` 切入 4-Byte Quad 内存映射读；<br>3. `up_invalidate_dcache(0x90000000, size)` + `up_invalidate_icache_all()` + `__DSB(); __ISB();`；<br>4. 开启 **MPU Region 12（`0x90000000`, 64 MB, `RO` + `Write-Through` + `S=0` + 按配置 `Exec`）**；<br>5. 调用 **`stm32h7_memory_refresh_window(xip_base, total_bytes)`** → 原地 `os_dma_update_window_policy()` 置为 `READ[\|EXECUTE] + WT + 32B`。 | 硬件就绪且清完残余缓存后才放行 MPU；原地刷新拓扑绝不干扰在途 UART/SPI/ADC/ETH DMA。 |
| **退出 XIP** (`xip_exit`) | 1. **最先关闭 MPU Region 12**（立即落回 R0 `NO_ACCESS + XN=1`）+ `__DSB(); __ISB();`；<br>2. 调用 **`stm32h7_memory_refresh_window(xip_base, total_bytes)`** → 原地 `os_dma_update_window_policy()` 恢复 `OS_MEMORY_ACCESS_NONE`；<br>3. `up_invalidate_dcache(0x90000000, size)` + `up_invalidate_icache_all()`；<br>4. 执行 `HAL_OSPI_Abort()` 使 OCTOSPI1 退出 Memory-Mapped 模式并回到 Indirect 模式。 | **防 BusFault 红线**：先关 MPU R12 再 `HAL_OSPI_Abort()`，杜绝两行指令间 Cortex-M7 投机预取撞击退出中的外设触发异步 BusFault！ |

> **为什么选用 `RO + Write-Through (WT)`**：与 `R2` 内部 Flash 一致，无脏行写回、享受 L1 I/D-Cache 突发填充，且任何误写入立刻被 MPU 捕获为 MemManage 故障。

---

## 4. STM32H723 OCTOSPI1 与 `U13 W25Q512JV` 硅级方案

### 4.1 核时钟、I/O 补偿与 HAL 控制面关键参数
- **核时钟扩展（`H723ClockPlan`）**：新增 `OspiClockSource`（`D1Hclk=0`, `Pll1Q=1`, `Pll2R=2`, `Clkp=3`，映射 `RCC_D1CCIPR.OSPISEL`）；V1.3 零开销复用已有 **`Pll2R = 200.000 MHz`**，经 `ClockPrescaler = 2` 得精确 **`100.000 MHz`**（≤ `W25Q512JV` 104/133 MHz 上限）；
- **总线时钟与高速 I/O 补偿**：同步开启 **`LL_AHB3_GRP1_PERIPH_OSPI1 | LL_AHB3_GRP1_PERIPH_OCTOSPIM`**，并调用共享幂等函数 **`stm32h7_enable_io_compensation()`** 保证 100 MHz `VeryHigh` 引脚边沿质量；
- **`HAL_OSPI_Init` 必配项**：配置 `OCTOSPIM` Port 1（`ClkPort=1`, `NCSPort=1`, `IOLowPort=PORT1_0_3`），`FifoThreshold=4`, `DualQuad=DISABLE`, `MemoryType=MICRON`, `DeviceSize=26` (`64 MB`), `ChipSelectHighTime=2`, `ClockMode=MODE_0`, `ClockPrescaler=2`, `SampleShifting=HALFCYCLE`, `DelayHoldQuarterCycle=DISABLE`, 显式设置 **`DelayBlockBypass = HAL_OSPI_DELAY_BLOCK_BYPASSED`**（避免 100 MHz SDR 模式下 DLYB 未校准延迟链导致采样漂移！）。

### 4.2 `W25Q512JVEIQ`（JEDEC `0xEF4020`, 64 MB）协议与易失 `QE=1`
- **握手与易失 `QE` 使能（`probe()`，1-line 轮询）**：
  1. 软复位 `0x66 (Enable Reset)` → `0x99 (Reset)` → 等 `50 us`；
  2. 读 JEDEC ID（`0x9F`）强校验等于 `expected_jedec_id`（`0xEF4020`），不匹配直接失败回滚；
  3. 读 SR2（`0x35`）检查 `QE`（bit 1）：若为 0，**优先使用易失写序列 `0x50 (Write Enable for Volatile Status Register)` + `0x31 (Write SR2)`** 瞬间置位 `QE = 1`（**零非易失擦写磨损、零 15 ms `t_W` 等待**，每次冷启均确定性生效；仅在颗粒不支持易失写时才回退 `0x06 + 0x31` 非易失写并等 `WIP == 0`）。
- **原生 4-Byte 专有指令集（零 3/4-Byte 模式失步）**：
  - **Quad 读 / XIP 读**：默认 `0x6C`（1-1-4 4-Byte, 8 Dummy，兼容性最高），可选 `0xEC`（1-4-4 4-Byte, 1B Mode `0x00` + 4 Dummy = 6 cycles）；
  - **Quad 页编程**：`0x34`（1-1-4 4-Byte，按 256B 页边界自动切分 + `0x06 WREN` + 受控轮询 `WIP == 0`）；
  - **擦除**：`0x21`（4 KB 扇区）与 `0xDC`（64 KB 块，大范围对齐擦除自动提速 10×）；轮询 `0x05 SR1` 期间调用 `os_typed_sleep_us` 让出 CPU；
  - **Indirect 传输模式**：支持 `Poll` 与 `Irq`（`OCTOSPI1_IRQn = 92`，32B FIFO 阈值中断）。

### 4.3 STM32H7 硬件配置结构体与 MPU Region 12 契约

```c
/* <arch/chip/stm32h7_ospi_flash.h> */
typedef struct stm32h7_ospi_flash_driver_config_t
{
  uintptr_t reg_base;              /* OCTOSPI1_BASE (0x52005000) */
  uintptr_t xip_base;              /* 0x90000000 */
  uint32_t  total_bytes;           /* 64 MB = 0x04000000 */
  uint32_t  erase_size;            /* 4096 */
  uint32_t  block_erase_size;      /* 65536 */
  uint32_t  page_size;             /* 256 */
  uint32_t  expected_jedec_id;     /* 0x00EF4020 */
  uint32_t  clock_prescaler;       /* 1..256 (V1.3 = 2 -> 100 MHz) */
  uint8_t   device_size_pow2;      /* 26 (2^26 = 64 MB) */
  uint8_t   quad_read_cmd;         /* 0x6C (1-1-4 4B) 或 0xEC (1-4-4 4B) */
  uint8_t   quad_read_dummy;       /* 8 (0x6C) 或 6 (0xEC) */
  uint8_t   quad_prog_cmd;         /* 0x34 (1-1-4 4B) */
  uint8_t   sector_erase_cmd;      /* 0x21 (4 KB 4B) */
  uint8_t   block_erase_cmd;       /* 0xDC (64 KB 4B) */
  uint8_t   transport_mode;        /* OS_TRANSPORT_POLL / OS_TRANSPORT_IRQ */
  uint8_t   irq_priority;          /* 8..15 */
  IRQn_Type irqn;                  /* OCTOSPI1_IRQn = 92 */
  bool      sample_shift_half;     /* true = HALFCYCLE */
  bool      allow_xip_execute;     /* MPU R12 XN=0 允许就地执行 */
  bool      volatile_qe_write;     /* true = 优先 0x50+0x31 易失置 QE */
} stm32h7_ospi_flash_driver_config_t;

/* <arch/chip/stm32h7_variant.h> 扩展外部 Flash XIP MPU Region 12 接口 */
os_result stm32h7_mpu_config_external_flash(uint8_t region_number,
                                            uint32_t base_addr,
                                            uint32_t size_bytes,
                                            bool allow_execute);
```
> `stm32h7_mpu_disable_region()` 同步放开 `MPU_REGION_NUMBER12`（原有 R10/R11 供 SDRAM）。

---

## 5. V1.3 实板硬件、`board.cs` 示例与实施边界

### 5.1 V1.3 `U13 W25Q512JV` 精确引脚表（6 根零冲突）

| OCTOSPI1 信号 | MCU 引脚 | STM32H723 复用 AF | 重要提示 |
| --- | --- | --- | --- |
| `OCTOSPIM_P1_NCS` | **`PG6`** | **AF10** | `VeryHigh` 推挽高速 |
| `OCTOSPIM_P1_CLK` | **`PB2`** | **AF9** | 100 MHz 时钟必配 `VeryHigh` + I/O 补偿 |
| `OCTOSPIM_P1_IO0..3` | **`PF8 / PF9 / PF7 / PF6`** | **全 AF10** | ⚠️ **H723 为 AF10（非 H743 AF9！）**；已锁定给 `U13`，禁与 `ADC3`/`FDCAN3` 共用 |

```csharp
// H723ClockPlan 新增 OspiSource = OspiClockSource.Pll2R (200 MHz)；删除手写 ExternalMemoryWindows["OCTOSPI1"]
Stm32H7OspiFlash.CreateQuad(
    "ospi0", H723, ClockPlan, H723.OCTOSPI1,
    ncs: H723.PG6, clk: H723.PB2,
    io0: H723.PF8, io1: H723.PF9, io2: H723.PF7, io3: H723.PF6,
    profile: OspiNorProfile.W25Q512JV,
    maxHz: 100_000_000,              // 自动求解 ClockPrescaler = 2 (100 MHz)
    sampleShiftingHalfCycle: true,
    allowXipExecute: true,
    transport: TransportMode.Irq,
    nvicPriority: 10),
```

### 5.2 实施文件边界与验收方案（`typed_ospi_test`）

| 层 | 文件 | 核心改动 |
| --- | --- | --- |
| 内核 MTD 族 | `mtd.h`、`backend/mtd.h`、`mtd.c` | 补齐 `OS_MTD_INVALID`、`xip_base`/`caps`、`os_mtd_xip_enter/exit`；XIP 期立即返 `OS_BUSY` 不入队；`close()` 先排空 `active_ops` 再 `xip_exit` |
| STM32H7 Host | `PartSelection.cs`、`H723ClockPlan.cs`、`H723HalRoutes.cs`、`Stm32H7OspiFlashNode.cs` | 新增 `OspiClockSource`、`OCTOSPI1` 路由、`OspiNorProfile.W25Q512JV`；实现 `IMemoryWindowContributor` + `IStm32H7ClockConsumer` |
| STM32H7 固件 | `stm32h7_start.c`、`stm32h7_variant.h`、`stm32h723_clock.c`、`stm32h7_ospi_flash.{h,c}` | 扩展 MPU R12、`OSPISEL`；复用 `stm32h7_enable_io_compensation()` 与 `stm32h7_memory_refresh_window()`；落地 4-Byte Quad + 易失 `QE` + `DLYB Bypass` + 安全 XIP 序列 |
| 板包与测试 | `board.cs`、`apps/testing/typed_ospi_test/` | 删除手工 `ExternalMemoryWindows["OCTOSPI1"]`，添加 `ospi0` 节点；新增 `typed_ospi_test` |

- **Host 单测（`mtd_test`）**：覆盖 XIP 状态机、`xip_active` 时 `read/write/erase` 立刻返 `OS_BUSY`、`close()` 先排空再自动 `xip_exit`、无 XIP 后端返 `OS_UNSUPPORTED`。
- **V1.3 `typed_ospi_test`**：`info`（核对 JEDEC `0xEF4020` / 64 MB / `xip_base=0x90000000` / `OS_MTD_CAP_XIP`）、`rw`（高地址 `0x03FF0000` 跨 16 MB 边界擦写校验）、`xip`（进 XIP → 验证 `read/write/erase` 立即返 `OS_BUSY` → 直读 `0x90000000 + 0x03FF0000` 字节 100% 一致与 1 MB 测速 → 退 XIP 验证 `read` 恢复且在并行 UART/ADC DMA 下零 `OS_BUSY` / 零 BusFault）。

---

## 6. 已拍板架构决策（Locked Decisions）

1. **复用 `OS_FAMILY_MTD = 4u` + `IMemoryWindowContributor`**：不造重复外设族；自动贡献 `OCTOSPI1` `0x90000000` 64 MB 窗口并删除 `board.cs` 手工条目。
2. **严格 XIP 仲裁 + `os_dma_update_window_policy` 原地刷新**：R0 `NO_ACCESS` 同步为 `OS_MEMORY_ACCESS_NONE`，XIP 期 `read/write/erase` 立即返 `OS_BUSY` 不入等待队列，`close()` 先排空 `active_ops` 再 `xip_exit`；进/出 XIP 按先开/先关 **MPU R12** 铁律并原地刷新策略，零 `OS_BUSY` 干扰其他 DMA。
3. **易失 `QE=1` + `DelayBlockBypass` + 共享 I/O 补偿**：优先 `0x50 + 0x31` 零磨损置 `QE=1`，显式 `HAL_OSPI_DELAY_BLOCK_BYPASSED`，复用 `Pll2R = 200 MHz / 2 = 100 MHz` 与共享 `stm32h7_enable_io_compensation()`。
