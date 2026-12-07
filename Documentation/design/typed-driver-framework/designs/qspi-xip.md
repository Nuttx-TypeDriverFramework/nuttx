# STM32H7 QUADSPI NOR Flash（Single-Bank & Dual-Flash 64 MB）与 XIP 设计规范

> **文档修订**：**v2（Gate A Round 2）** — 已 100% 闭环 Round 1 双独立资深架构师评审全部 **13 项发现（2 P0 / 5 P1 / 5 P2 / 1 P3）**。
> **文档定位**：Gate A 架构设计规格 — STM32H7 `QUADSPI` NOR Flash 强类型后端（支持 Single-Bank `Bank1`/`Bank2` 与 Dual-Flash 8-bit 64 MB，含 Memory-Mapped XIP），直接接入既有 **`OS_FAMILY_MTD = 4u`**。
> **状态**：Proposed v2 — 提交双独立资深架构师 **Gate A Round 2** 复审（硬门禁：`>= 9.5 / 10 APPROVE`，`0 P0 / 0 P1`）。
> **规范基线**：
> 1. [PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)（#1 权威总纲、Gate 1–8、§6 上游接缝）
> 2. [v2-requirements.md](../v2-requirements.md)（DEC-1..17、规则 B1–B6、§5.0–6.4）
> 3. [nuttx/AGENTS.md](../../../../AGENTS.md)（零向后兼容 Delete First、最小侵入上游、HAL-First 纪律）
> 4. [devicetree-dsl-v3.md](devicetree-dsl-v3.md)（v3 纯声明式 `DeviceNode` 记录、代数联合类型、`GetHashCode()` 覆写、T1–T14）
> 5. [emitter-v3.md](emitter-v3.md)（`ConfigSchema` 净化 — 零虚假外设 `CIdent`）
> 6. [octospi.md](octospi.md)（STM32H7 `OS_FAMILY_MTD` XIP + MPU R12 + `IMemoryWindowContributor` 标杆先例）
> **硅片与板级基线**：`STM32H743XIH6`（RM0433 Ch.23 `QUADSPI`、DS12110 SDR 133 MHz 上限、Errata `ES0392`）、`ics-stm32h743xi` Core Board V1.1（`U3 + U4` = 2 × `W25Q256JVEIQ` = 64 MB Dual-Flash @ `0x90000000`）。

---

## 0. Gate A Round 1 评审闭环矩阵（13 / 13 = 100%）

| # | 级别 | 发现摘要 | v2 落点 | 精确修复 |
| :---: | :---: | :--- | :---: | :--- |
| 1 | **P0** | `256 MiB` 叠加 `ES0392` `FSIZE+1` 得 `FSIZE=28`（`512 MiB`）越出 `0x90000000..0x9FFFFFFF` 硬件窗 | §2.2(1), §2.3, §4.1, §5.3, §6.1(4) | 收紧 `MaxFlashSizeBytes` / `STM32H7_QSPI_MAX_BYTES = 128 MiB`（`128u * 1024u * 1024u`），保证 `fsize_reg = log2(total_bytes) ∈ [20..27]` 且 `2^(FSIZE+1) <= 256 MiB` |
| 2 | **P0** | `HAL_QSPI_Abort()` 门控 `(State & 0x2U)`（`stm32h7xx_hal_qspi.c:2165`）在 `ERROR`/`READY+BUSY` 态静默空转 | §2.1, §2.3, §3.2 | 新增 100% HAL/LL 统一恢复例程 `qspi_recover_abort(st)`（关 IT → 条件 `HAL_QSPI_Abort` → 异常时 `DeInit` + `stm32h7_ll_bus_clock_control(st->rcc_bus_group, st->rcc_bus_periph, true, true)` + `Init` → 清粘滞标志）；`bus_group`/`ll_bus_periph` 由 `stm32h7_find_rcc_config(dev)` 读取缓存，零硬编码 |
| 3 | **P1** | 24/32-bit `address_size_bits`、`0xEB`/`0xEC` 1-4-4 帧、`per_chip_bytes`、`BlockEraseCmd` 与 `HAL_QSPI_Init` 不变量 | §2.2(6), §4.1, §5.3 | 锁定 `{0x6C,0xEC}→32`、`{0x6B,0xEB}→24`；按 `per_chip_bytes` 校验 `24-bit <= 16 MiB`（放行 Dual-Flash `2×16 MiB`）；`0xEC`/`0xEB` 统一 1-4-4 + `AlternateByteMode`（单数）+ `dummy >= 2`；校验 `BlockEraseSize == 0 \|\| BlockEraseCmd != 0`；锁定 `FlashID`/`FifoThreshold = 4u`/`ClockMode = MODE_0` |
| 4 | **P1** | `MaxSdrClockHz` 误沿用 H723 `140 MHz` | §5.3, §6.1(4) | 修正为 STM32H743 `DS12110` SDR 标称上限 **`133_000_000u`** |
| 5 | **P1** | `xip_enter()` 步骤 4/5 失败回滚时 `SR.BUSY==0` 同样触发 `HAL_QSPI_Abort()` 不清 `FMODE=11` | §3.2 | 抽统一辅助 `qspi_leave_mem_mapped(st)` = `qspi_recover_abort(st)` + 轻量 1/2 B `RDSR1 (0x05)`，供 `xip_exit()` 与 `xip_enter()` 回滚共用 |
| 6 | **P1** | `stm32h7_qspi_dual.h` 规划器缺 `total_bytes` 越界/`len==0`/2 的幂防御校验 | §4.2, §6.2 | 两规划器改为返回 `bool` 并接收 `uint32_t total_bytes`，前置 `len==0` 零返回、防 `uint32_t` 溢出与非法 `page_size`；§6.2 扩充全套防御负例 |
| 7 | **P1** | 漏列 `BootArtifactsChecks.cs:664` H743 DTB 精确字节数更新 | §7 (`QSPI-WP3`) | 显式纳入 `QSPI-WP3`，同步更新 `h743Dtb.Length`（`% 4 == 0`）并锁定 H723 (`31_096`) / H723-B (`8_044`) 零字节变化 |
| 8 | P2 | `mtd_test` 默认偏移写死 `0x03FFE000` | §6.3 | 改为 `os_mtd_get_info()` 后动态计算 `info.total_bytes - info.erase_size` |
| 9 | P2 | `QspiFlash.cs` `MasterMask`/`CacheLineBytes`/`Bind`/`Support`/null 守卫与 H723 `AlsoSupport` 误放行 | §1.1, §5.2, §5.3, §7 | 精确给出 `MemoryWindows`、`Bind`、`Support`、null 守卫；`Stm32H7LineProfile` 增默认 `bool hasQuadspi = false`（H743 为 `true`），`ValidateAlsoSupportClock` 拒绝非 QUADSPI SoC |
| 10 | P2 | `HAL_MDMA` 在 `stm32h7xx_hal_conf.h` 与 `CMakeLists.txt` 重复门控 | §3.1, §7 (`QSPI-WP2`) | 合并为 `#if defined(CONFIG_STM32H7_OSPI_FLASH) \|\| defined(CONFIG_STM32H7_QSPI_FLASH)` 与 CMake `OR` 守卫（注明与 `FMC_SDRAM`/未来 `JPEG` 协同） |
| 11 | P2 | `ES0392` 章节号随版本漂移且漏列 `CCR=0` 挂死与内部时序临界勘误处置 | §2.3 | 全部改为 ST `ES0392` 精确英文勘误标题；补齐 `Wrong data ... after indirect`（`RDSR1` 清 `AR=0`）、`CCR` 清零挂死与 `QUADSPI internal timing criticality` PVT 处置 |
| 12 | P2 | `sizeof(os_mtd_info)` 误算为 24 B（实为 32 B）且缺 `noinline` 防栈帧内联放大 | §4.3 | 修正 `os_mtd_info = 32 B` + 缓存 `rcc_bus_*` → `~692 B <= 768 B`；对 `qspi_wait_wip_clear`/`qspi_send_simple_cmd`/`qspi_read_reg` 标 `__attribute__((noinline))` |
| 13 | P3 | 单 Bank `>= 1 MB` vs Dual `>= 2 MB` 措辞、`0xFF` 非 ECC NOR 说明、`H723.QUADSPI` 运行期异常 | §2.2(5), §4.1, §6.1(1) | 全部精确补齐 |

---

## 1. 架构定位：零新外设族、零内核改动、零基础设施重写

### 1.1 完全复用既有 `OS_FAMILY_MTD = 4u`（内核零行改动）

经逐行核对现网源码，既有 `OS_FAMILY_MTD` 契约与 STM32H7 平台底座已 100% 满足 `QUADSPI`（含 Dual-Flash 64 MB 与 XIP）的全部需求，**以下 9 处核心底座均保持 0 行改动**：

| 底座层 | 现网已核实文件 | 已就绪能力（0 行改动） |
| --- | --- | --- |
| MTD 公开 API | `nuttx/include/nuttx/typed/mtd.h` | `OS_MTD_CAP_XIP`、`os_mtd_info`（`total_bytes`/`erase_size`/`page_size`/`jedec_id`/`xip_base`/`caps`）、`os_mtd_xip_view`、`os_mtd_xip_enter/exit` |
| MTD 后端契约 | `nuttx/include/nuttx/typed/backend/mtd.h` | `os_mtd_backend_ops` 完整 9 回调（`open`/`close`/`abort`/`get_info`/`read`/`write`/`erase`/`xip_enter`/`xip_exit`） |
| MTD 族运行时 | `nuttx/drivers/typed/mtd/mtd.c` | XIP 态立即拒绝 `read/write/erase`（返 `OS_BUSY` 不入队）；`xip_enter` 等待在途 Indirect 排空；`close()` 排空后自动 `xip_exit()`；动态按 `info.erase_size` 校验擦除对齐（天然支持 Dual-Flash 8 KB 扇区） |
| 平台启动/解码 | `nuttx/drivers/typed/platform/boot.c`, `dtb_decode.c` | 全数据驱动 Stage 30 (`OS_INIT_LEVEL_BUS`) probe、`OS_DRIVER_WITH_PRIV` 精确私有池绑定 |
| CSConfig 族与通用层 | `Families/MtdFamily.cs`, `NuttXFamilyRegistry.cs`, `Config/`, `Hardware/`, `Codegen/` | `QuadNorSpec`（13 字段芯片无关颗粒规格）、`MtdFamily` 容量合并与多驱动独立 `drv_priv` 配额 |
| STM32H7 时钟模型 | `Stm32H7ClockPlan.cs`, `H743ClockPlan.cs`, `H723ClockPlan.cs` | `QspiClockSource`、`QspiKerHz`、`QspiKernelHz(QUADSPIPeripheral)`、`WireOspiSource` 已完整定义 |
| STM32H7 时钟固件 | `stm32h743_clock.c:151-175`, `stm32h7_start.c:1107-1124` | `RCC_PERIPHCLK_QSPI` 选源与 `stm32h7_periph_clock_hz(RCC_PERIPHCLK_QSPI)` 查询已完整落地 |
| STM32H7 MPU & I/O 补偿 | `stm32h7_start.c:327-470`, `stm32h7_memory.c` | `MPU_REGION_NUMBER12`（`0x90000000..0xA0000000`, `1..256 MB`, `RO+WT`）、`stm32h7_mpu_validate/config_external_flash`、`stm32h7_mpu_disable_region`、`stm32h7_memory_refresh_window`、`stm32h7_enable_io_compensation` 已全部就位 |
| H743 引脚 AF 表 | `H743PinAfData.cs:148-174` | 全部 25 条 `QUADSPI_*` 引脚复用映射已完整录入 |

> **跨板与跨系列正交性（Gate 1 / Gate 2 / Gate 3）**：
> - `Winbond.w25qxx` 新增 `W25qxx.W25Q256JV`（`QuadNorSpec`），**零 `ST.`/`stm32`/`HAL_` 引用**；
> - `QspiFlash` 驱动仅由 `H743HalRoutes.Table.Quadspi` + `LineProfile.HasQuadspi = true` 激活，**`STM32H723` / `ics-stm32h723zg` 与 `ics-stm32h723zg-b` 保持 0 字节变更**；
> - 上层应用统一经 `<nuttx/typed/mtd.h>` + `OS_ALIAS_STORAGE`（或 `/dev/typed/storage`）访问，无需感知底层是 SPI `W25Qxx`、H723 `OCTOSPI1` 还是 H743 `QUADSPI` Dual-Flash。

---

## 2. STM32H743 `QUADSPI` 硅片真相、Dual-Flash 硬件不变量与 `ES0392` 勘误防线

### 2.1 STM32H743 `QUADSPI` 与 `OCTOSPI` 的 6 项本质硬件差异

| 维度 | H723 `OCTOSPI` (`stm32h7_ospi_flash`) | H743 `QUADSPI` (`stm32h7_qspi_flash`) | 本设计处理方式 |
| --- | --- | --- | --- |
| 时钟分频语义 | `HAL_OSPI_Init` 接收 `1..256`，HAL 内写 `PRESCALER = val - 1` | **`HAL_QSPI_Init` 直接把 `Init.ClockPrescaler` 写入 `CR.PRESCALER`（不减 1）**，`f_QSPI = f_ker / (CR.PRESCALER + 1)` | DTB 存人类可读 `clock_divider`（`1..256`），驱动传入 **`Init.ClockPrescaler = cfg->clock_divider - 1u`**，彻底杜绝 off-by-one |
| I/O 管理器时钟 | 需 2 个 RCC 门控（`OSPIx` + `OCTOSPIM`） | 无 `OCTOSPIM`，仅 1 个 RCC 门控（`LL_AHB3_GRP1_PERIPH_QSPI = 0x4000`） | 仅声明 1 条 `Stm32H7Providers.Rcc` 资源，驱动经 `stm32h7_find_rcc_config(dev)` 查表 |
| 延迟链 `DLYB` | 必须显式 `HAL_OSPI_DELAY_BLOCK_BYPASSED` | SDR 模式不使用 `DLYB_QUADSPI`（复位默认 `DEN=0`），依赖 `QSPI_SAMPLE_SHIFTING_HALFCYCLE` + I/O 补偿 | 默认 `SampleShiftingHalfCycle = true` + `stm32h7_enable_io_compensation()` |
| Memory-Mapped 配置 | 需先配 `READ_CFG` + `WRITE_CFG` 再 `HAL_OSPI_MemoryMapped` | 单次 `HAL_QSPI_MemoryMapped(&hqspi, &read_cmd, &mm_cfg)` 直接进入只读映射 | 单步 HAL 调用，无虚构 `WRITE_CFG` |
| Dual-Flash 并行 | 本项目未启用 | **核心场景**：`CR.DFM = 1`（`QSPI_DUALFLASH_ENABLE`），8-bit 并行双片 64 MB | 完整封装 Dual-Flash 几何/交织/对齐不变量（§2.2） |
| `HAL_QSPI_Abort` 状态门控缺陷 | `HAL_OSPI_Abort` 总是退出 MM | **活代码核实 `stm32h7xx_hal_qspi.c:2165,2209`**：① 仅在 `(State & 0x2U) != 0` 时执行，`ERROR` (`0x04`) 或超时置回 `READY` (`0x01`) + `SR.BUSY==1` 时静默空转；② `SR.BUSY==0` 时置 `READY` 却不清 `CCR.FMODE=11` | 统一通过 **`qspi_recover_abort(st)`** + **`qspi_leave_mem_mapped(st)`** 彻底闭环（§2.3, §3.2） |

### 2.2 Dual-Flash 模式（`QSPI_DUALFLASH_ENABLE`, `DFM = 1`）六条硬不变量（RM0433 §23.3.2 & §23.5）

在 Dual-Flash 模式下，Bank 1（`U3 W25Q256JVEIQ`）与 Bank 2（`U4 W25Q256JVEIQ`）共享 `QUADSPI_CLK`（`PF10`）与 `QUADSPI_BK1_NCS`（`PG6`），所有命令与地址并行广播到两颗 Flash，数据相按字节交织（**偶数逻辑地址 → Bank 1，奇数逻辑地址 → Bank 2**）：

1. **逻辑几何自动倍增与 `128 MiB` 容量上限（保障 `ES0392` `FSIZE+1 <= 256 MiB`）**：
   板级 `board.cs` 只声明单颗物理颗粒 `Profile = W25qxx.W25Q256JV`（32 MiB / 4 KB / 64 KB / 256 B），Host 节点在 `DualFlash` 模式下自动推导并输出合并逻辑几何：
   - `total_bytes = chip.TotalBytes * 2` = **`64 MiB`**（`0x04000000`），以 `ulong` 计算防 32 位溢出并校验 **`total_bytes <= 128 MiB`**（单 Bank `[1 MiB .. 128 MiB]`、Dual-Flash `[2 MiB .. 128 MiB]`），确保 `ES0392` `fsize_reg = log2(total_bytes) ∈ [20..27]`、`2^(FSIZE+1) <= 256 MiB` 严格落于 `0x90000000..0x9FFFFFFF` 硬件窗内（不侵入 `0xA0000000` FMC Bank 4）；
   - `page_size = chip.PageSize * 2` = **`512 B`**（且校验 `<= STM32H7_QSPI_MAX_PAGE_BYTES = 512`）；
   - `erase_size = chip.EraseSize * 2` = **`8192 B`**（两片同步擦除 4 KB 扇区）；
   - `block_erase_size = chip.BlockEraseSize * 2` = **`131072 B`**（两片同步擦除 64 KB 块；若 `block_erase_size != 0`，同时强制 `block_erase_cmd != 0`）。

2. **`QUADSPI_AR` 硬件自动右移与偶地址约束（RM0433 §23.5.6）**：
   - `DFM = 1` 时，硬件自动将 `QUADSPI_AR[0]` 强制锁 0，并在 SPI 总线上向两颗 Flash 并行发出 **`QUADSPI_AR[31:1]`**（即 `Address >> 1`）——覆盖 Memory-Mapped、Indirect Read/Write 及 Indirect Erase（`DataMode = QSPI_DATA_NONE`）全部模式；
   - **铁律**：软件向 `cmd.Address` 始终传入**合并逻辑偶地址**（如最后一个 8 KB 扇区 `0x03FFE000` → 硬件向两片发出 `0x01FFF000`），**绝不在软件中再手工 `>> 1`**。

3. **`QUADSPI_DLR[0]` 硬件硬连为 `1`（仅允许偶数字节长度，RM0433 §23.5.4）**：
   - `DFM = 1` 时，硬件将 `DLR[0]` 强制置 `1`，故 `DLR + 1` 恒为**偶数**（2, 4, 6, ...）。
   - **寄存器读取与写入必须用 2 字节 / 6 字节**：
     - **`RDID (0x9F)`**：`NbData = 6u`（交织返回 `[B1_mfr, B2_mfr, B1_type, B2_type, B1_cap, B2_cap]`）；驱动重建 `jedec_b1` 与 `jedec_b2` 并**强制校验两颗芯片均严格等于 `expected_jedec_id`（`0x00EF4019`）**，防止 Bank 2 虚焊/错料静默通过。
     - **`RDSR1 (0x05)` / `RDSR2 (0x35)`**：`NbData = 2u`（`buf[0]` = Bank 1，`buf[1]` = Bank 2）；判断 `WIP == 0` 要求 **`((sr1[0] | sr1[1]) & 0x01u) == 0u`**，判断 `QE == 1` 要求 **`((sr2[0] & sr2[1]) & 0x02u) != 0u`**。
     - **`WRSR2 (0x31)`（致命陷阱根治）**：严禁传 `NbData = 1u`（硬件强置 `DLR=1` 会令 `HAL_QSPI_Transmit` 越界读栈上第 2 字节写入 Bank 2 SR2，可能误锁 Bank 2 `CMP`/`LB` 保护位！）。必须先读回两片 `sr2[2]`，构造 **`wval[2] = { sr2[0] | QE, sr2[1] | QE }`**，以 **`NbData = 2u`** 广播 `0x50`（易失 VSR 写使能，零非易失磨损；不支持时回退 `0x06` + 等双片 `WIP==0`）+ `0x31`，并回读 2 字节验证双片 `QE == 1` 均生效。

4. **Dual-Flash 硬件 Auto-Polling 双片同步匹配（`HAL_QSPI_AutoPolling_IT`）**：
   - 核实 `stm32h7xx_hal_qspi.c:1651-1675`：在 `DFM = 1` 下，配置 `StatusBytesSize = 2u`、`Match = 0x0000u`、`Mask = 0x0101u`（单 Bank 为 `StatusBytesSize = 1u, Mask = 0x0001u`）、`MatchMode = QSPI_MATCH_MODE_AND`、`AutomaticStop = QSPI_AUTOMATIC_STOP_ENABLE`、`Interval = 0x0100u`（100 MHz 下 2.56 µs/次），硬件并行检查两颗 Flash 的 `SR1.WIP == 0` 后触发单次 `HAL_QSPI_StatusMatchCallback` 唤醒信号量；
   - **线程让出与中止兼容**：在 `OS_TRANSPORT_IRQ` 运行期全程零 CPU 忙等、休眠于 `st->xfer_sem`；在 `probe()`（NVIC 尚未使能）与 `OS_TRANSPORT_POLL` 模式下自动走与 `stm32h7_ospi_flash.c` 一致的合作式 `RDSR1`（1 B / 2 B）+ `os_typed_sleep_us(50..1000 us)` 轮询，保证 45 ms/150 ms 擦除期不饿死其他线程且即时响应 `os_mtd_close()` 中止。

5. **Dual-Flash 非对齐/奇数地址与奇数长度 Indirect 读/写透明适配**：
   `<nuttx/typed/mtd.h>` 的 `os_mtd_read`/`os_mtd_write` 允许任意字节偏移与长度。驱动在 `stm32h7_qspi_dual.h`（纯 C 零 HAL 头文件，可直接在 Host Clang ASan 下穷举单测）封装带完整边界检查的切分算法：
   - **Indirect Read 切分**：
     - **奇首字节**（`(offset & 1u) != 0u`）：读偶地址 `offset & ~1u` 的 2 字节至 `uint8_t pair[2]`，取 `pair[1]` 写入 `buf[0]`，`offset++, buf++, len--`；
     - **偶对齐主体**（`even_len = len & ~1u`）：直接零拷贝按块（IRQ `65536 B` / Poll `4096 B`，均为偶数）读入 `buf`；
     - **奇尾字节**（`(len & 1u) != 0u`）：读偶地址 `offset + even_len` 的 2 字节至 `pair[2]`，取 `pair[0]` 写入 `buf[even_len]`（因单 Bank `total_bytes >= 1 MiB`、Dual-Flash `total_bytes >= 2 MiB` 且为 2 的幂，末偶地址 `<= total_bytes - 2` 永不越界）。
   - **Indirect Write 偶对齐 + NOR `0xFF` 无损填充**：
     - 对标准无内部页 ECC 的 NOR Flash（non-ECC NOR，如 `W25Qxx`），编程仅能将 `1 → 0`，写入 `0xFF` 对相邻已编程字节是严格物理无操作（`old & 0xFF == old`），无需 Read-Modify-Write；
     - 对页内切片 `[addr, addr + chunk)`（`page_size = 512` 必为偶数）：计算 `lead = addr & 1u`、`hw_addr = addr & ~1u`、`hw_len = (lead + chunk + 1u) & ~1u`、`trail = hw_len - lead - chunk`；数学保证 `[hw_addr, hw_addr + hw_len)` 严格落于同一 512 B 逻辑页（两片各自同一 256 B 物理页）内；
     - 填入实例私有 `st->tx_page_buf[512]`（零任务栈开销）：`if (lead) buf[0] = 0xFF; memcpy(buf + lead, src, chunk); if (trail) buf[lead + chunk] = 0xFF;` → 发 `WREN (0x06)` + `Quad Prog (0x34)`（`Address = hw_addr`, `NbData = hw_len`）→ 等双片 `WIP == 0`。

6. **3-Byte / 4-Byte 寻址契约、`0xEB`/`0xEC` 1-4-4 帧与 `HAL_QSPI_Init` 不变量**：
   - **地址宽度由读指令唯一确定**（Host 与固件 `validate_hw_config()` 双重强校验）：
     - `quad_read_cmd ∈ {0x6C, 0xEC}` → `address_size_bits = 32`（`QSPI_ADDRESS_32_BITS`，原生 4-Byte 无状态指令集，永不发有状态 `EN4B (0xB7)`）；
     - `quad_read_cmd ∈ {0x6B, 0xEB}` → `address_size_bits = 24`（`QSPI_ADDRESS_24_BITS`）；
     - 其余任何读指令一律拒绝（`OSCFG_VALUE_RANGE` / `OS_INVALID_ARGUMENT`）。
   - **按单颗物理容量 `per_chip_bytes` 校验 24-bit 上限**：
     - `per_chip_bytes = (flash_mode == STM32H7_QSPI_MODE_DUAL_FLASH) ? (total_bytes / 2u) : total_bytes`；
     - 拒绝 `address_size_bits == 24 && per_chip_bytes > 16 MiB`（**不拿逻辑 `total_bytes` 误杀**，从而合法放行 Dual-Flash `2 × 16 MiB = 32 MiB` 3-Byte 配置，同时拦截单颗 32 MiB `W25Q256JV` 误配 3-Byte 指令）。
   - **`0xEC` 与 `0xEB` 统一 1-4-4 帧格式**：
     - 两条指令均使用 `AddressMode = QSPI_ADDRESS_4_LINES`、`AlternateByteMode = QSPI_ALTERNATE_BYTES_4_LINES`（注意 `stm32h7xx_hal_qspi.h:150` 成员名为单数 `AlternateByteMode`）、`AlternateBytesSize = QSPI_ALTERNATE_BYTES_8_BITS`、`AlternateBytes = 0x00u`、`DummyCycles = quad_read_dummy - 2u`；
     - Host 与固件双重强制 `quad_read_dummy >= 2u && quad_read_dummy <= 31u`（防止 `dummy - 2` 下溢）；`0x6C`/`0x6B` 使用 1-1-4（`AddressMode = QSPI_ADDRESS_1_LINE`, `AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE`, `DummyCycles = quad_read_dummy`）。
   - **`HAL_QSPI_Init` 固定硬件不变量**：
     - `Init.FlashID = (cfg->flash_mode == STM32H7_QSPI_MODE_BANK2) ? QSPI_FLASH_ID_2 : QSPI_FLASH_ID_1`（Dual-Flash 下 HAL 忽略 `FlashID`，设为 `FLASH_ID_1` 保持确定性）；
     - `Init.DualFlash = (cfg->flash_mode == STM32H7_QSPI_MODE_DUAL_FLASH) ? QSPI_DUALFLASH_ENABLE : QSPI_DUALFLASH_DISABLE`；
     - `Init.FifoThreshold = 4u`（偶数阈值，满足 Dual-Flash 2 字节配对要求）；
     - `Init.ClockMode = QSPI_CLOCK_MODE_0`、`Init.ClockPrescaler = cfg->clock_divider - 1u`、`Init.FlashSize = cfg->fsize_reg`。

### 2.3 STM32H743 勘误表 `ES0392` 与 ST HAL 缺陷防护矩阵（按官方精确英文勘误标题）

| 勘误标题（ST `ES0392` / ST HAL 活代码） | 硬件 / HAL 机理 | 本设计确定性根治方案（100% 官方 HAL/LL，零裸寄存器写） |
| --- | --- | --- |
| **`ES0392`: "Memory-mapped read of last memory byte fails"** | CPU 读 `base + 2^(FSIZE+1) - 1` 所在 32 B Cache 行时，QUADSPI 预取撞击 `FSIZE` 上界返回 `0x00` 或导致 AXI 挂死 | 设 `DCR.FSIZE = fsize_reg = log2(total_bytes)`（64 MB 时设为 **`26`** 即 `2^27 = 128 MB`），容量上限收紧为 **`128 MiB`**（`FSIZE <= 27`, `2^(FSIZE+1) <= 256 MiB`），同时 **MPU R12 与 `xip_view.size_bytes` 严格锁定真实容量 `64 MB`**（末字节 `0x93FFFFFF` 预取 `0x94000000` 合法无挂死，CPU 越界被 MPU R0 拦截） |
| **`ES0392`: "Wrong data can be read in memory-mapped after an indirect mode operation"** | 若从 Indirect 直接进 Memory-Mapped 时 `QUADSPI_AR[1:0] != 0` 或状态机未清零，可能读出移位脏数据 | `xip_enter()` 在 `HAL_QSPI_MemoryMapped()` 前必先执行 `qspi_wait_wip_clear()`（发送 `RDSR1 (0x05)`，`AddressMode == NONE`）；已核实 **`stm32h7xx_hal_qspi.c:2590`** 在无地址指令路径自动执行 `CLEAR_REG(hqspi->Instance->AR)`，保证每次进入 MM 前 **`AR == 0`** |
| **`ES0392`: "Extra data written in the FIFO at the end of a read transfer"** | 间接读结束时 FIFO 可能压入多余预取字节 | 绝不使用 `DLR = 0xFFFFFFFF`；`HAL_QSPI_Receive` / `HAL_QSPI_IRQHandler` 严格按 `RxXferCount` 停读；异常路径统一经 `qspi_recover_abort()` 复位清 FIFO |
| **`ES0392`: "QUADSPI hangs when QUADSPI_CCR is cleared"** | 向 `QUADSPI_CCR` 写入全 `0x00000000` 可致外设挂死 | 驱动永不向 `CCR` 写 0；退出 XIP 走 `qspi_leave_mem_mapped()` 下发有效 `RDSR1 (0x05)`（非零 `IMODE`/`DMODE`/`INSTRUCTION`）安全覆写 `CCR` |
| **`ES0392`: "QUADSPI internal timing criticality"`** | 特定温度/电压/频率拐点下内部同步临界可能引发状态锁死 | `probe()` 起始脉冲复位 + `qspi_recover_abort()` 全复位兜底已覆盖启动与异常自愈；ST 可选的 `EN=0`/自由时钟 `<127` 周期同步序列明确列为 **PVT 温压拐点认证跟踪项**（WP3 先在 `ics-stm32h743xi` 100 MHz SDR + `SSHIFT=1` + I/O 补偿实测；若 PVT 复现，则在单点 `qspi_es0392_sync_reset()` 内按 `SKILL.md §6` 硅片勘误豁免隔离落地） |
| **ST HAL `HAL_QSPI_Abort()` 状态门控与空读缺陷（`stm32h7xx_hal_qspi.c:2165,2209`）** | ① `(State & 0x2U)` 门控令 `ERROR` (`0x04`) 或 `READY` (`0x01`) + `BUSY==1` 时静默空转；② 不关 `IT_*` 易致中断风暴；③ `BUSY==0` 时不清 `CCR.FMODE=11` | ① 统一 **`qspi_recover_abort(st)`**（见 §3.2）：自旋锁内禁全部 `QSPI_IT_*` + `__DSB()` → 若 `(HAL_QSPI_GetState & 0x2u)` 则调 `HAL_QSPI_Abort()` → 若失败或 `State != READY` 或 `QSPI_FLAG_BUSY != RESET`，走 `HAL_QSPI_DeInit()` → `stm32h7_ll_bus_clock_control(st->rcc_bus_group, st->rcc_bus_periph, true, true)` → `HAL_QSPI_Init()` → 清全部标志；② **`qspi_leave_mem_mapped(st)`** 追加 1/2 B `RDSR1 (0x05)` 强制清除 `FMODE=11` |
| **Winbond `t_SHSL2 >= 50 ns` 片选高电平时间** | 100 MHz 下 2 周期仅 20 ns，不满足擦写后最小 `/CS` 拉高时间 50 ns | Host 按实际总线频率自动推导 `cs_high_time_cycles = clamp(ceil(50 ns * actualHz) + 1, 2, 8)`（100 MHz → `6` 周期 = `60 ns >= 50 ns`），映射官方 `QSPI_CS_HIGH_TIME_*_CYCLE` |

---

## 3. 传输模式决策、统一错误恢复与 XIP / MPU / Cache 状态机

### 3.1 传输模式决策：`Poll` + `Irq`（默认 `Irq`），不引入间接模式 `MDMA`

| 对比项 | `Poll` + `Irq`（本设计采用，对齐 `OspiFlash`） | Indirect `MDMA`（明确不采用） |
| --- | --- | --- |
| **热路径读性能** | 高速读直接走 **Memory-Mapped XIP (`0x90000000`)** 64-bit AXI + L1 D-Cache 32 B 突发填充（Dual-Flash 8-bit @ 100 MHz 线速 **100 MB/s**，实测预期 **60–85 MB/s**），零 MDMA 介入 | MDMA 走 Indirect 32 B FIFO 反而受 `FTHRES` 握手限制且慢于 AXI XIP |
| **写入/擦除瓶颈** | `W25Q256JV` 页编程 `t_PP = 0.4 ms typ / 3.0 ms max`（512 B），FIFO 推送仅占 `5.1 µs`（`< 1.3%`）；IRQ 模式下 `HAL_QSPI_AutoPolling_IT` 全程休眠等待 `WIP==0` | 仅能优化 `< 1.3%` 推送耗时，却需抢占共享 MDMA 通道与中断线 |
| **内存与缓冲区安全** | 支持任意对齐用户 `uint8_t *buf`（包括 DTCM 栈缓冲 `0x20000000`），零 Bounce、零 Cache 行破坏 | MDMA 无法直达 DTCM 且对非 32 B 对齐用户 RX 缓冲需额外 Bounce 中转 |
| **ST HAL 共享 `MDMA` 编译门控** | 因 `stm32h7xx_hal_qspi.c` 内部静态引用 `HAL_MDMA_*`（`stm32h7xx_hal_qspi.h:109`），将 `stm32h7xx_hal_conf.h` 与 `chip/CMakeLists.txt` 的 `HAL_MDMA` 门控统一合并为 **`#if defined(CONFIG_STM32H7_OSPI_FLASH) \|\| defined(CONFIG_STM32H7_QSPI_FLASH)`**（与既有 `FMC_SDRAM` / 未来 `JPEG` 共享守卫，零重复宏与重复源文件；运行期 `hqspi.hmdma = NULL`，0 MDMA 通道占用） | — |

### 3.2 统一恢复例程 `qspi_recover_abort()` / `qspi_leave_mem_mapped()` 与 XIP 时序

**两个单一职责内部辅助例程（100% HAL/LL，零裸寄存器写，所有错误/超时/中止/XIP-退出共用）**：

1. **`qspi_recover_abort(stm32h7_qspi_flash_state *st)`**（返回 `os_result`）：
   - Step 1：自旋锁 `st->lock` 内执行 `__HAL_QSPI_DISABLE_IT(&st->hqspi, QSPI_IT_TO | QSPI_IT_SM | QSPI_IT_FT | QSPI_IT_TC | QSPI_IT_TE); __DSB();`；
   - Step 2：若 `((uint32_t)HAL_QSPI_GetState(&st->hqspi) & 0x2u) != 0u`，调用 `HAL_QSPI_Abort(&st->hqspi)`；
   - Step 3：若 `HAL_QSPI_Abort()` 非 `HAL_OK`，**或** `HAL_QSPI_GetState(&st->hqspi) != HAL_QSPI_STATE_READY`，**或** `__HAL_QSPI_GET_FLAG(&st->hqspi, QSPI_FLAG_BUSY) != RESET`（精准捕获 `HAL_QSPI_STATE_ERROR` 与超时后 `READY+BUSY` 漏网）：执行 `HAL_QSPI_DeInit(&st->hqspi)` → `stm32h7_ll_bus_clock_control(st->rcc_bus_group, st->rcc_bus_periph, true, true)` → `HAL_QSPI_Init(&st->hqspi)`（复用已保存在 `st->hqspi.Init` 中的完整配置）；
   - Step 4：执行 `__HAL_QSPI_CLEAR_FLAG(&st->hqspi, QSPI_FLAG_TC | QSPI_FLAG_TE | QSPI_FLAG_SM | QSPI_FLAG_TO);`，若 `HAL_QSPI_Init()` 失败返回 `QSPI_ERR(OS_IO_ERROR, ...)`，否则返回 `OS_RESULT_OK`。
2. **`qspi_leave_mem_mapped(stm32h7_qspi_flash_state *st)`**（返回 `os_result`）：
   - 调用 `qspi_recover_abort(st)`；若成功，随后执行一次 1/2 字节 `qspi_read_reg(st, QSPI_CMD_READ_SR1, sr1, is_dual ? 2u : 1u, 200u)`，强制将 `CCR.FMODE` 离 MM 覆写回 Indirect 并核验双片在线。**同时被 `xip_exit()` 与 `xip_enter()` 步骤 4/5 失败回滚调用**。

STM32H743 的 **MPU Region 0** 在 Stage 0 将 `0x90000000..0x9FFFFFFF` 守卫为 `NO_ACCESS + XN=1`，彻底阻断 Indirect 期间的 Cortex-M7 投机预取。`QUADSPI` 独占 **MPU Region 12**（`0x90000000`, `64 MB`，H743 上 `R0..R9, R11(SDRAM), R14(D2_SRAM3)` 已占，`R12` 完全空闲且 `stm32h7_start.c:336` 已支持）：

```mermaid
sequenceDiagram
  participant App as Application (os_mtd)
  participant Fam as OS_FAMILY_MTD (mtd.c)
  participant Drv as stm32h7_qspi_flash.c
  participant HW as QUADSPI + MPU R12 + Cache + Topology

  Note over HW: Boot / Indirect 态: MPU R12 OFF (落回 R0 NO_ACCESS+XN), 窗口 access=NONE
  App->>Fam: os_mtd_xip_enter(mtd, &view, deadline)
  Fam->>Drv: ops->xip_enter() [已排空在途 Indirect]
  Drv->>HW: 1. qspi_wait_wip_clear() -> 双片 WIP==0 且 RDSR1 自动清 AR=0
  Drv->>HW: 2. HAL_QSPI_MemoryMapped(quad_read_cmd, TIMEOUT_DISABLE)
  Drv->>HW: 3. up_invalidate_dcache(0x90000000, +64MB) + up_invalidate_icache_all() + DSB/ISB
  Drv->>HW: 4. stm32h7_mpu_config_external_flash(R12, 0x90000000, 64MB, allow_exec) [RO+WT]
  Drv->>HW: 5. stm32h7_memory_refresh_window(0x90000000, 64MB, READ[|EXEC]) [原地刷新]
  Note over Drv: 若步骤 4/5 任一失败: 关 R12 + DSB/ISB -> 刷新 NONE -> 清 Cache -> qspi_leave_mem_mapped()
  Fam-->>App: OS_OK (view.base=0x90000000, size=64MB)

  Note over App,HW: XIP 活跃期: read/write/erase 立即返 OS_BUSY; abort() 严禁触发 qspi_recover_abort()

  App->>Fam: os_mtd_xip_exit(mtd) [或 os_mtd_close() 自动触发]
  Fam->>Drv: ops->xip_exit()
  Drv->>HW: 1. MANDATORY FIRST: stm32h7_mpu_disable_region(R12) + DSB/ISB [阻断投机预取!]
  Drv->>HW: 2. stm32h7_memory_refresh_window(0x90000000, 64MB, NONE)
  Drv->>HW: 3. up_invalidate_dcache(0x90000000, +64MB) + up_invalidate_icache_all() + DSB/ISB
  Drv->>HW: 4. qspi_leave_mem_mapped(st) [qspi_recover_abort + RDSR1 离 MM]
  Drv-->>Fam: OS_OK (仅在步骤 4 返回 OS_OK 后清除 xip_active)
```

> **安全红线摘要**：
> - `R12` 采用 **`RO + Normal Write-Through + S=0`**（与内部 Flash `R2` 一致）；误写立刻触发 MemManage Fault；
> - `probe()` 初始化时先通过 `stm32h7_find_rcc_config(dev)` 缓存 `st->rcc_bus_group` / `st->rcc_bus_periph`，并调用 `stm32h7_ll_bus_clock_control(st->rcc_bus_group, st->rcc_bus_periph, true, true)` 脉冲复位外设，消除调试器热复位遗留忙态；
> - **`stm32h7_qspi_abort()`**：`st->xip_active == true` 时绝不置 `abort_requested` 或调用 `qspi_recover_abort()`，确保退出 XIP 时 MPU R12 先关红线永不被破坏。

---

## 4. C 硬件契约、纯 C Dual-Flash 防御规划器与内存/栈预算

### 4.1 公开芯片驱动头文件（`modules/ST/soc/stm32/h7/native/include/stm32h7_qspi_flash.h`）

```c
#ifndef __MODULES_ST_STM32H7_INCLUDE_STM32H7_QSPI_FLASH_H
#define __MODULES_ST_STM32H7_INCLUDE_STM32H7_QSPI_FLASH_H

#include <arch/chip/stm32h7_variant.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef USE_HAL_DRIVER

typedef enum stm32h7_qspi_flash_mode
{
  STM32H7_QSPI_MODE_BANK1      = 0u,
  STM32H7_QSPI_MODE_BANK2      = 1u,
  STM32H7_QSPI_MODE_DUAL_FLASH = 2u
} stm32h7_qspi_flash_mode;

struct stm32h7_qspi_flash_driver_config
{
  uintptr_t reg_base;              /* QSPI_R_BASE (0x52005000) */
  uintptr_t xip_base;              /* QSPI_BASE (0x90000000) */
  uint32_t  total_bytes;           /* 逻辑总容量: 单 Bank 1..128 MB, Dual-Flash 2..128 MB (64 MB) */
  uint32_t  erase_size;            /* 逻辑扇区: 单片 4096 或 Dual-Flash 8192 */
  uint32_t  block_erase_size;      /* 逻辑块: 单片 65536 或 Dual-Flash 131072 (0=禁用) */
  uint32_t  page_size;             /* 逻辑页: 单片 256 或 Dual-Flash 512 (<= 512) */
  uint32_t  expected_jedec_id;     /* 单颗 24-bit JEDEC ID (如 0x00EF4019; Dual 校验双片) */
  uint32_t  clock_divider;         /* 实际分频 1..256 (HAL Init.ClockPrescaler = divider - 1) */
  uint8_t   flash_mode;            /* stm32h7_qspi_flash_mode: BANK1 / BANK2 / DUAL_FLASH */
  uint8_t   mpu_region;            /* MPU_REGION_NUMBER12 (0x90000000) */
  uint8_t   fsize_reg;             /* DCR.FSIZE (ES0392: log2(total_bytes) in 20..27, 64MB=26) */
  uint8_t   cs_high_time_cycles;   /* 1..8 (按 actualHz 自动推导 >= 50ns, 100MHz=6) */
  uint8_t   address_size_bits;     /* 32 (0x6C/0xEC) 或 24 (0x6B/0xEB 且 per_chip_bytes <= 16MB) */
  uint8_t   quad_read_cmd;         /* 0x6C / 0xEC (4B) 或 0x6B / 0xEB (3B) */
  uint8_t   quad_read_dummy;       /* 0x6C/0x6B: 0..31 (8); 0xEC/0xEB: 2..31 (6) */
  uint8_t   quad_prog_cmd;         /* 0x34 (4B) 或 0x32 (3B) */
  uint8_t   sector_erase_cmd;      /* 0x21 (4B) 或 0x20 (3B) */
  uint8_t   block_erase_cmd;       /* 0xDC (4B) 或 0xD8 (3B); block_erase_size != 0 时必非 0 */
  uint8_t   transport_mode;        /* OS_TRANSPORT_POLL / OS_TRANSPORT_IRQ */
  IRQn_Type irqn;                  /* QUADSPI_IRQn (92) */
  bool      sample_shift_half;     /* true = QSPI_SAMPLE_SHIFTING_HALFCYCLE */
  bool      allow_xip_execute;     /* MPU R12 XN=0 允许就地取指执行 */
  bool      volatile_qe_write;     /* true = 优先 0x50+0x31 易失置 QE */
};

typedef struct stm32h7_qspi_flash_priv_storage
{
  _Alignas(8) uint8_t opaque[768];
} stm32h7_qspi_flash_priv_storage;

OS_DRIVER_DECLARE(stm32h7_qspi_flash_driver,
                  struct stm32h7_qspi_flash_driver_config);

#endif /* USE_HAL_DRIVER */

#ifdef __cplusplus
}
#endif

#endif /* __MODULES_ST_STM32H7_INCLUDE_STM32H7_QSPI_FLASH_H */
```

### 4.2 纯 C 零 HAL 的 Dual-Flash 防御性几何/交织辅助头（`stm32h7_qspi_dual.h`）

将全部 Dual-Flash 位运算与切片逻辑抽离至零 HAL 依赖的内部头 `modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_qspi_dual.h`（驱动与 Host Clang ASan 测试共享编译，杜绝双份实现）：

```c
bool stm32h7_qspi_decode_jedec(bool is_dual, const uint8_t *raw,
                               uint32_t expected,
                               uint32_t *out_b1, uint32_t *out_b2);
bool stm32h7_qspi_sr_all_clear(bool is_dual, const uint8_t *sr, uint8_t mask);
bool stm32h7_qspi_sr_all_set(bool is_dual, const uint8_t *sr, uint8_t mask);

bool stm32h7_qspi_plan_read_split(bool is_dual,
                                  uint32_t total_bytes,
                                  uint32_t offset,
                                  uint32_t len,
                                  stm32h7_qspi_read_plan *out);

bool stm32h7_qspi_plan_write_page(bool is_dual,
                                  uint32_t total_bytes,
                                  uint32_t page_size,
                                  uint32_t addr,
                                  uint32_t remaining,
                                  stm32h7_qspi_write_plan *out);
```

**强制防御性契约（不可信输入与零长度边界）**：
1. 两个规划器先检查 `out == NULL || offset > total_bytes || len > total_bytes - offset || (is_dual && (total_bytes & 1u) != 0u)`（使用差值比较绝不发生 `uint32_t` 加法回绕），失败立即返回 `false`；
2. **`len == 0u` / `remaining == 0u` 必须先于奇偶位检查处理**：清零 `*out` 并立即返回 `true`（杜绝 `offset` 为奇且 `len == 0` 时发生 `len--` 无符号下溢！）；
3. `stm32h7_qspi_plan_write_page()` 额外拒绝 `page_size == 0u || (page_size & (page_size - 1u)) != 0u || (is_dual && page_size < 2u)`，返回 `false`；
4. 成功时保证：`plan_read_split` 输出的 `head_hw_addr`/`mid_addr`/`mid_len`/`tail_hw_addr` 在 `is_dual` 下全为偶数、全在 `[0, total_bytes)` 内且 `(has_head ? 1 : 0) + mid_len + (has_tail ? 1 : 0) == len`；`plan_write_page` 输出的 `hw_addr`/`hw_len` 在 `is_dual` 下全为偶数、`hw_len <= page_size` 且 `[hw_addr, hw_addr + hw_len)` 严守同一逻辑页边界。

### 4.3 私有状态、`sizeof` 与任务/中断栈预算（严格遵守 `cpp-no-large-stack-temporaries`）

- **零静态实例数组**：通过 `OS_DRIVER_WITH_PRIV(stm32h7_qspi_flash_driver, struct stm32h7_qspi_flash_driver_config, stm32h7_qspi_flash_priv_storage, stm32h7_qspi_flash_probe)` 由 CSConfig 按板级实配精确生成 `g_os_drv_priv_stm32h7_qspi_flash_driver[EXACT_N]`；
- **私有状态 `stm32h7_qspi_flash_state` 精确内存账本（ARMv7-M ILP32）**：
  - 侵入式与指针：`os_mtd_backend` (4 B) + `os_irq_listener` (8 B) + `dev`/`cfg`/`mtd_port` (12 B) = **24 B**
  - `QSPI_HandleTypeDef hqspi`（`USE_HAL_QSPI_REGISTER_CALLBACKS == 0`）= **76 B**
  - `os_mtd_info info`（8 B `total_bytes` + 5 × 4 B 字段 + 4 B 8-byte 尾对齐）= **32 B**
  - 同步原语：`spinlock_t lock` (4 B) + `sem_t xfer_sem` (≤ 24 B) = **≤ 28 B**
  - 静态页缓冲：`uint8_t tx_page_buf[512]` = **512 B**（容纳 Dual-Flash 512 B 页编程 + `0xFF` 填充，**绝不落栈**）
  - 控制与 RCC 缓存：`rcc_bus_periph` (4 B) + `attached_irqn` (4 B) + `rcc_bus_group` (1 B) + 7 × `bool` (7 B) = **16 B**
  - **总计**：**`~688–692 B <= 768 B`**（编译期 `_Static_assert` 双重校验 `sizeof` 与 `_Alignof`）。
- **任务栈与中断栈预算（`-fstack-usage` 门禁）**：
  - 所有栈上 HAL 临时结构体均为微型聚合：`QSPI_CommandTypeDef` (**56 B**)、`QSPI_AutoPollingTypeDef` (**24 B**)、`QSPI_MemoryMappedTypeDef` (**8 B**)，以及 `uint8_t pair[2]` / `jedec_raw[6]` / `sr[2]`；
  - **强制 `__attribute__((noinline))` 防止 `-Og` / `-O2` 内联放大**：对 `qspi_wait_wip_clear()`、`qspi_send_simple_cmd()`、`qspi_read_reg()` 显式标注 `__attribute__((noinline))`，避免各自局部 `QSPI_CommandTypeDef`（56 B）叠加并入 `stm32h7_qspi_write`/`erase`/`probe` 栈帧，锁定驱动单函数最大栈帧 **`<= 160 B`**（远低于 1024 B 红线与 4096 B NSH 栈）；
  - ISR 路径（`stm32h7_qspi_isr` → `HAL_QSPI_IRQHandler` → `HAL_QSPI_*Callback` → `nxsem_post`）：**`<= 96 B`**，零 VLA、零阻塞、零堆分配。

---

## 5. Host C# 模型、DSL v3 代数设计与 `ics-stm32h743xi` 零冲突板级声明

### 5.1 Winbond 器件包（芯片无关）：`W25qxx.W25Q256JV`

在 `modules/Winbond/devices/w25qxx/host/W25qxx.cs` 新增 1 个芯片无关常量（与既有 `W25Q512JV` 并列，0 行 ST 耦合）：

```csharp
/// <summary>
/// Chip-independent JEDEC / 4-byte Quad-SPI NOR flash geometry and command specification
/// for Winbond W25Q256JV-IQ (256 Mbit = 32 MiB, JEDEC 0xEF4019). Zero SoC dependencies.
/// </summary>
public static QuadNorSpec W25Q256JV { get; } = new(
    Name: "W25Q256JV",
    ExpectedJedecId: 0x00EF4019u,
    TotalBytes: 32u * 1024u * 1024u,
    EraseSize: 4096u,
    BlockEraseSize: 65536u,
    PageSize: 256u,
    QuadReadCmd: 0x6C,
    QuadReadDummy: 8,
    QuadProgCmd: 0x34,
    SectorEraseCmd: 0x21,
    BlockEraseCmd: 0xDC,
    VolatileQeWrite: true,
    MaxHz: 104_000_000u);
```

### 5.2 STM32H7 `QUADSPIPeripheral` 路由与子系列能力标识（仅 H743 拥有，H723 零侵入）

- `Stm32H7LineProfile.cs` 新增可选默认参数 `bool hasQuadspi = false` 与只读属性 `public bool HasQuadspi { get; }`（向后零破坏既有 `H723HalRoutes` 构造调用）；
- `Resources.cs` 扩展 `QUADSPIPeripheral` 属性：`RegisterBase`, `RegisterBaseMacro`, `XipBase`, `XipBaseMacro`, `InterruptNumber`, `IrqMacro`, `BusGroupMacro`, `BusGroupVal`, `BusPeriphMacro`, `BusPeriphVal`, `PeriphClkMacro`, `PeriphClkVal`；
- `Stm32H7BaseRoutes.cs` 新增 `QuadspiRoute` 并在 `Stm32H7RouteTable` 增加 `public QuadspiRoute? Quadspi { get; init; }`（默认 `null`）；
- `H743HalRoutes.cs` 设置 `hasQuadspi: true` 并填入经 `stm32h743xx.h` / `stm32h7xx_ll_bus.h` / `stm32h7xx_hal_rcc_ex.h` 核实的单源事实：
  - `RegisterBase = 0x52005000u` (`"QSPI_R_BASE"`), `XipBase = 0x90000000u` (`"QSPI_BASE"`), `Irq = 92` (`"QUADSPI_IRQn"`)
  - `BusGroup = "STM32H7_LL_BUS_AHB3_GRP1"` (`3UL`), `BusPeriph = "LL_AHB3_GRP1_PERIPH_QSPI"` (`0x00004000UL`)
  - `PeriphClk = "RCC_PERIPHCLK_QSPI"` (`0x02000000UL`)
- `STM32H7.cs` 在 `Device.QUADSPI` 分支中：当 `routes.Quadspi is { } qspi` 时传递完整路由构造 `QUADSPIPeripheral`。

### 5.3 DSL v3 `QspiFlash` 节点与代数接线类型 `QspiFlashWiring`

严格落实 `devicetree-dsl-v3.md`（代数联合消灭非法状态、T2 `GetHashCode()` 覆写、`Bind()` 延迟绑定与重映射语义、零急切时钟求解）与 `emitter-v3.md`（净化 `ConfigSchema` 零虚假外设 `CIdent`）：

```csharp
public enum QspiFlashMode : byte
{
    Bank1     = 0,
    Bank2     = 1,
    DualFlash = 2,
}

public abstract record QspiFlashWiring
{
    private QspiFlashWiring() { }
    public abstract QspiFlashMode Mode { get; }

    public static QspiFlashWiring Bank1(IReadOnlyList<ChipPin> data) => new Bank1Wiring(data);
    public static QspiFlashWiring Bank2(IReadOnlyList<ChipPin> data) => new Bank2Wiring(data);
    public static QspiFlashWiring DualFlash(
        IReadOnlyList<ChipPin> bank1,
        IReadOnlyList<ChipPin> bank2) => new DualFlashWiring(bank1, bank2);

    internal sealed record Bank1Wiring(IReadOnlyList<ChipPin> Data) : QspiFlashWiring
    {
        public override QspiFlashMode Mode => QspiFlashMode.Bank1;
    }
    internal sealed record Bank2Wiring(IReadOnlyList<ChipPin> Data) : QspiFlashWiring
    {
        public override QspiFlashMode Mode => QspiFlashMode.Bank2;
    }
    internal sealed record DualFlashWiring(
        IReadOnlyList<ChipPin> Bank1Data,
        IReadOnlyList<ChipPin> Bank2Data) : QspiFlashWiring
    {
        public override QspiFlashMode Mode => QspiFlashMode.DualFlash;
    }
}

public sealed record QspiFlash : DeviceNode, IBindableDeviceNode, IMemoryWindowContributor, IStm32H7ClockConsumer
{
    public const uint MaxSdrClockHz     = 133_000_000u; // DS12110 STM32H743 VOS0 QUADSPI SDR ceiling
    public const uint MinFlashSizeBytes = 1u * 1024u * 1024u;
    public const uint MaxFlashSizeBytes = 128u * 1024u * 1024u; // Caps ES0392 FSIZE+1 <= 256 MiB MM window
    public const uint MaxPageBytes      = 512u;                 // Covers Dual-Flash 2 x 256 B pages
    public const uint MinDivider        = 1u;
    public const uint MaxDivider        = 256u;

    public QspiFlash(
        string name,
        QUADSPIPeripheral instance,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "") : base(name, callerFile, callerMember) { ... }

    public QUADSPIPeripheral Instance { get; init; }
    public required ChipPin Ncs { get; init; }
    public required ChipPin Clk { get; init; }
    public required QspiFlashWiring Wiring { get; init; }
    public required QuadNorSpec Profile { get; init; }
    public uint MaxHz { get; init; } = 100_000_000u;
    public uint? ClockDivider { get; init; }            // null => auto-solve ceil(kerHz / EffectiveMaxHz)
    public bool SampleShiftingHalfCycle { get; init; } = true;
    public bool AllowXipExecute { get; init; } = true;
    public PollOrIrq Transfer { get; init; } = Io.Irq;
    public byte NvicPriority { get; init; } = 10;
    public string? WindowName { get; init; }

    public IDeviceNode Bind(NodeBindContext ctx)
    {
        if (ctx.IsRemapOnly)
            return this with { };
        var part = Stm32H7BindHelpers.BindPart(ctx, Source, Name);
        var clock = Stm32H7BindHelpers.BindClock(ctx, Source, Name);
        return this with { BoundPart = part, BoundClock = clock };
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public static DriverSupport Support(
        uint maxDevices = 1,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        MtdFamily.Support(DriverRef, maxDevices, file, member);
}
```

**Host 侧核心契约与自动推导规则**：
1. **自动内存窗口贡献（`IMemoryWindowContributor`）**：
   - 自动向 `/memory-windows` 贡献 `QUADSPI`（或自定义 `WindowName`）：
     - `CpuBase = Instance.XipBase` (`0x90000000`), `DmaBase = Instance.XipBase`
     - `Size = EffectiveTotalBytes`（Dual-Flash 下 `64 MB`；超出 `MaxFlashSizeBytes` 或未绑定有效配置时 `yield break`）
     - `MasterMask = (1UL << (int)PartSelection.MdmaMasterId) | (1UL << (int)PartSelection.Dma2dMasterId) | (1UL << (int)PartSelection.LtdcMasterId)`（RM0433 Figure 1 D1 AXI 矩阵直连 `QUADSPI` 端口的只读主控）
     - `Access = AllowXipExecute ? MemoryAccess.ReadExecute : MemoryAccess.Read`
     - `CachePolicy = CachePolicy.WriteThrough`, `CacheLineBytes = Part.CacheLineBytes`（严禁硬编码 `32`）；
   - 启动期 `stm32h7_memory.c` 读活 MPU R0（`NO_ACCESS`）自动将运行期初始权限守卫为 `NONE`，直至 `xip_enter()` 启用 R12 并调用 `stm32h7_memory_refresh_window()`。
2. **引脚、空值安全与信号校验（`Validate` & `Resources`）**：
   - `Resources` / `HwConfig` / `Validate` 对 `Wiring is null`、`Ncs is null`、`Clk is null`、`Profile is null` 及 `Data`/`Bank1Data`/`Bank2Data` 为 `null`、长度 `!= 4` 或含 `null` 元素全部执行显式空守卫（绝不抛 NRE，全部产出结构化 `OSCFG_PIN_CONFLICT` / `OSCFG_CONFIG_MISSING` 诊断）；
   - `Bank1`：`Ncs` → `QUADSPI_BK1_NCS`，`Clk` → `QUADSPI_CLK`，4 根 `Data` → `QUADSPI_BK1_IO0..3`（共 6 根）；
   - `Bank2`：`Ncs` → `QUADSPI_BK2_NCS`，`Clk` → `QUADSPI_CLK`，4 根 `Data` → `QUADSPI_BK2_IO0..3`（共 6 根）；
   - `DualFlash`：`Ncs` → `QUADSPI_BK1_NCS`（RM0433 §23.3.2 共享片选），`Clk` → `QUADSPI_CLK`，`Bank1Data` → `QUADSPI_BK1_IO0..3`，`Bank2Data` → `QUADSPI_BK2_IO0..3`（共 10 根，全部 `AlternatePushPull / PinPull.None / PinSpeed.VeryHigh`，单条 `Stm32H7Providers.Gpio` 资源，远小于 `MaxPinsPerResource = 64`）；
   - 严检：`Part.LineProfile.HasQuadspi`、引脚归属同一 `Part`、零重复 GPIO 线、每脚支持对应信号且 AF 可查、外设资源锁 `("quadspi", Instance.Name)`。
3. **净化 `ConfigSchema`（遵循 `emitter-v3.md`）**：
   `QspiFlashDriverConfigSchema` 中 `reg_base` / `xip_base` 用 `new CInt(0UL, CIntKind.UIntPtr)`，`irqn` 用 `new CInt(0UL, CIntKind.I32)`，`mpu_region` / `flash_mode` 用 `new CInt(0UL, CIntKind.U8)`，**零虚假外设 `CIdent`**；真实 `HwConfig` 才发射 `QSPI_R_BASE`、`QSPI_BASE`、`QUADSPI_IRQn`、`MPU_REGION_NUMBER12`、`STM32H7_QSPI_MODE_*`。
4. **时钟与 `AlsoSupport` 校验（I39 + 跨子系列防误用守护）**：
   - `ValidateAgainstClockPlan` 校验 `plan.QspiKernelHz(Instance) > 0` 及跨衍生板内核时钟一致；
   - `Stm32H7AlsoSupportClockRegistry` 新增 `[QspiFlash.DriverRef.ConfigSymbol] = QspiFlash.ValidateAlsoSupportClock`：
     - 先查 **`if (fwClock.Plan.LineProfile is not { HasQuadspi: true })`** → 立即报 `OSCFG_TOPOLOGY`（精准拦住 H723 `AlsoSupport([QspiFlash.Support()])`，不因继承默认 `QspiKerHz` 漏过！）；
     - 再查 `if (fwClock.Plan.QspiKerHz == 0u)` → 报 `OSCFG_CLOCK_CONFLICT`；
   - 自动计算 `EffectiveClockDivider`、`ActualClockHz`（校验 `<= Math.Min(EffectiveMaxHz, MaxSdrClockHz)`）、`CsHighTimeCycles`（`clamp(ceil(50ns * ActualClockHz) + 1, 2, 8)`）、`EffectiveFsizeReg`（`Log2(EffectiveTotalBytes)`，`64 MB → 26`，范围 `20..27`）。

### 5.4 `ics-stm32h743xi` 10 根引脚零冲突核验与 DSL v3 板级声明

经对照 `modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs`（全 16 设备：FMC SDRAM2、TIM3/PB0、4×GPIO、USART1、LTDC 28 脚、DMA2D、I2C2/4、SDMMC1、USB2_OTG_FS）与 `H743PinAfData.cs:148-174` 逐引脚交叉核查，**全部 10 根引脚、IRQ 92 与 MPU R12 均为 0 冲突**：

| 物理信号（核心板 V1.1 `U3 + U4`） | MCU 引脚 | `H743PinAfData.cs` 信号与 AF | 板内占用复核 | 冲突 |
| --- | --- | --- | --- | --- |
| `QSPI_CS`（U3+U4 共用 `/CS`） | **`PG6`** | `QUADSPI_BK1_NCS`（**AF10**, L153） | 未用（FMC 仅用 `PG0,1,4,5,8,15`） | **无** |
| `QSPI_CLK`（U3+U4 共用 `CLK`） | **`PF10`** | `QUADSPI_CLK`（**AF9**, L150） | 未用（FMC 仅用 `PF0..5,11..15`） | **无** |
| Bank 1 `IO0`（U3） | **`PF8`** | `QUADSPI_BK1_IO0`（**AF10**, L156） | 未用 | **无** |
| Bank 1 `IO1`（U3） | **`PF9`** | `QUADSPI_BK1_IO1`（**AF10**, L159） | 未用 | **无** |
| Bank 1 `IO2`（U3） | **`PF7`** | `QUADSPI_BK1_IO2`（**AF9**, L161） | 未用 | **无** |
| Bank 1 `IO3`（U3） | **`PF6`** | `QUADSPI_BK1_IO3`（**AF9**, L164） | 未用 | **无** |
| Bank 2 `IO0`（U4） | **`PH2`** | `QUADSPI_BK2_IO0`（**AF9**, L167） | 未用（FMC 仅用 `PH6,7,8..15`） | **无** |
| Bank 2 `IO1`（U4） | **`PH3`** | `QUADSPI_BK2_IO1`（**AF9**, L169） | 未用 | **无** |
| Bank 2 `IO2`（U4） | **`PG9`** | `QUADSPI_BK2_IO2`（**AF9**, L171） | 未用 | **无** |
| Bank 2 `IO3`（U4） | **`PG14`** | `QUADSPI_BK2_IO3`（**AF9**, L173） | 未用 | **无** |

**`ics-stm32h743xi/devicetree/board.cs` 声明增量**（复用现有 `PLL2R = 200 MHz` → 精准 `100.0 MHz`，0 额外 PLL 开销）：

```csharp
// Clock 新增 1 行（零开销复用既有 PLL2R = 200 MHz -> QSPI Divider=2 -> 100.0 MHz）
QspiSource = QspiClockSource.Pll2R,

// Devices 新增 Stage 30 节点（U3 + U4: 2x W25Q256JVEIQ = 64 MB Dual-Flash @ 100 MHz, XIP @ 0x90000000）
new QspiFlash("qspi0", H743.QUADSPI)
{
    Ncs = H743.PG6, Clk = H743.PF10,
    Wiring = QspiFlashWiring.DualFlash(
        bank1: [H743.PF8, H743.PF9, H743.PF7, H743.PF6],
        bank2: [H743.PH2, H743.PH3, H743.PG9, H743.PG14]),
    Profile = W25qxx.W25Q256JV,
},

// Aliases 新增 1 行（保持与 H723 相同的跨板可选 storage 语义）
Alias.Optional("storage", "qspi0"),
```

同步在 `modules/ICS/boards/ics-stm32h743xi/module.json` 增加 `"Winbond.w25qxx"` 依赖（与 `ics-stm32h723zg/module.json` 对齐）。`ics-stm32h723zg` **零改动、零出现 `QspiFlash`**。

---

## 6. 多层验证策略与通用 `mtd_test` 实板测试计划

### 6.1 CSConfig Host C# 单元测试（`nuttx/tools/CSConfig/Tests/QspiFlashChecks.cs`）

1. **厂商与系列正交性**：校验 `QspiFlash.cs` 零 `Winbond`/`W25Q`/`0x00EF4019` 字符串；`W25qxx.cs` 零 `ST.`/`stm32`/`HAL_`；`H723` / `H723-B` 产物零字节变化；在 `H723` 访问 `H723.QUADSPI` 在运行期抛出 `InvalidDataException("OSCFG_TOPOLOGY: ...")`；在 `H723` 声明 `Firmware.AlsoSupport = [QspiFlash.Support()]` 报 `OSCFG_TOPOLOGY`；
2. **H743 实板正例**：`qspi0` 自动推导出 `EffectiveTotalBytes = 64 MiB`、`EffectiveEraseSize = 8192`、`EffectiveBlockEraseSize = 131072`、`EffectivePageSize = 512`、`EffectiveClockDivider = 2`（`100 MHz`）、`EffectiveCsHighTimeCycles = 6`、`EffectiveFsizeReg = 26`、`IMemoryWindowContributor` 贡献 `QUADSPI` `0x90000000` `64 MiB` `Mdma|Dma2d|Ltdc` `ReadExecute WT 32B`、`typed_firmware.c` 精确生成 `g_os_drv_priv_stm32h7_qspi_flash_driver[1u]` 且零冗余 `ConfigSchema` 断言；
3. **Single-Bank `Bank1` / `Bank2` 与 3-Byte Dual-Flash 正例**：验证 6 脚配置、`BK1_NCS` vs `BK2_NCS` 信号切换、单 Bank 几何不翻倍（32 MiB / 4 KB / 256 B / `fsize_reg = 25`）、3-Byte 单颗 `16 MiB` 及 Dual-Flash `2 × 16 MiB = 32 MiB`（`0x6B`/`0xEB`, `address_size_bits = 24`）均合法放行；
4. **负例矩阵**：错误引脚 AF、引脚复用冲突、null `Wiring` / 非 4 脚列表、超 **`128 MiB`** 容量上限（如 Dual-Flash `2 × 128 MiB = 256 MiB` 拒收！）、Dual-Flash 页超 `512 B`、3-Byte 指令配 `per_chip_bytes > 16 MiB`、`0xEC`/`0xEB` 配 `dummy < 2`、`BlockEraseSize != 0 && BlockEraseCmd == 0`、超 **`104 MHz` / `133 MHz`** 频率上限、非法 `NvicPriority`（`< 8` 或 `> 15`）、`DerivedBoard` 跨板指纹 I39 一致性、`HardwareContractsChecks.cs` 反射 `GetHashCode()` 断言通过。

### 6.2 Host Clang ASan / UBSan 测试（`nuttx/drivers/typed/tests/test_qspi_dual_geom.c`）

直接编译生产头 `stm32h7_qspi_dual.h` 并以虚拟双片 NOR 仿真器（2 × 16 KB 物理镜像，带真实 NOR `&=` 位清除语义与硬件强制 `AR[0]=0`/`DLR[0]=1` 校验断言）执行全覆盖测试：
- `RDID` 6 字节交织解码（双片一致通过；Bank 1 或 Bank 2 任一失配/全 `0xFF` 均拒绝）；
- `SR1` / `SR2` 2 字节读写（验证任一片 `WIP=1` 未完成、任一片 `QE=0` 未就绪、双片独立位保留不互相覆盖）；
- **全边界与防御性规划测试**：
  - 正常/非对齐边界：`(0,1)`, `(1,1)`, `(1,2)`, `(1,3)`, `(511,2)`, `(510,515)`, `(total-1,1)`, `(total-2,2)`, `(total-3,3)` —— 断言每次硬件发射的 `hw_addr` 与 `hw_len` 均严格为偶数、绝不跨 512 B 页边界、相邻未写字节 100% 保持原值、与模拟 XIP 线性视图逐字节一致；
  - 零长度与溢出/非法参数：`len == 0`（偶偏移 `0` 与奇偏移 `1` 均返回 `true` 且零下溢）、`uint32_t` 回绕 `(0xFFFFFFFD, 4)`、`offset > total_bytes`、`out == NULL`、非法非 2 的幂 `page_size` 与 Dual-Flash `page_size < 2` 全部安全返回 `false`；
- 既有 `test_mtd_xip.c` 全绿回归（含 8 KB 逻辑扇区对齐校验）。

### 6.3 通用实板验证工具 `mtd_test`（`apps/testing/typed_mtd_test/`）

为避免复制粘贴 `typed_ospi_test`，新建控制器无关的通用 `mtd_test`（默认通过 `os_mtd_open_path("/dev/typed/storage", &mtd)` 打开，支持 `-d <alias-or-path>`，可在 H743 QSPI / H723 OSPI / SPI W25Qxx 上复用）；未传 `[offset]` 时，在 `os_mtd_get_info()` 后**动态推导默认测试偏移 `info.total_bytes - info.erase_size`**（自动适配 H743 64 MB/8 KB → `0x03FFE000`、H723 64 MB/4 KB → `0x03FFF000` 及任意 SPI NOR 最末扇区）：

| 命令 | 验证内容（`ics-stm32h743xi` 实板预期结果） |
| --- | --- |
| `mtd_test info` | 输出 `total_bytes=67108864 (64 MB)`、`erase_size=8192 B`、`page_size=512 B`、`jedec_id=0x00EF4019`、`xip_base=0x90000000`、`caps=0x00000001 (XIP=yes)` |
| `mtd_test rw [offset]` | 默认最末扇区 `0x03FFE000`（跨单颗 16 MB 边界验证 4B 地址）：擦除 → 验全 `0xFF` → 写 16 × 512 B 伪随机流 → 回读逐字节比对 + 输出擦/写/读耗时（µs） |
| `mtd_test unaligned [offset]` | 验证奇偏移/奇长度/跨 512 B 页边界读/写（`+1/1B`, `+3/515B`, `+2/513B`），验证相邻未写字节无损保持 |
| `mtd_test xip [offset]` | 默认最末扇区 `0x03FFE000`（含**最末字节 `0x93FFFFFF`** 验证 `ES0392` 规避）：写基准 → 进 XIP → 验 `read/write/erase` 立刻返 `OS_BUSY` → CPU 直读 `0x93FFE000..0x93FFFFFF` 100% 一致 → **1 MB 顺序 XIP 读测速（MB/s）** → 空读即退 XIP 回归测试 → 退 XIP 后立即验证 Indirect 读恢复，全程零 BusFault / MemManage Fault |

---

## 7. 不相交工作包划分（`QSPI-WP1..3`）

| 工作包 | 职责与严格文件范围 | 前置依赖 | 验收硬门禁 |
| --- | --- | --- | --- |
| **`QSPI-WP1`** | **Winbond 颗粒 + STM32H7 Host 模型与 `QspiFlash` 节点**<br/>• `modules/Winbond/devices/w25qxx/host/W25qxx.cs`（+`W25Q256JV`）<br/>• `modules/ST/soc/stm32/h7/devicetree/STM32H7/{Stm32H7LineProfile.cs,Resources.cs,STM32H7.cs}`<br/>• `modules/ST/soc/stm32/h7/host/{Stm32H7BaseRoutes.cs,STM32H743/H743HalRoutes.cs,IStm32H7ClockConsumer.cs,QspiFlash.cs}`<br/>• `modules/ST/soc/stm32/h7/CSConfig.cs`（+`STM32H7_QSPI_FLASH`）<br/>• `nuttx/tools/CSConfig/Tests/QspiFlashChecks.cs` | 无 | `dotnet test` / `QspiFlashChecks.cs` + `OspiFlashChecks.cs` + `HardwareContractsChecks.cs` + `check_architecture_boundaries.py` 全绿 |
| **`QSPI-WP2`** | **STM32H7 原生 `QUADSPI` 驱动 + 纯 C 防御几何头 + Host ASan 单测**<br/>• `modules/ST/soc/stm32/h7/native/include/stm32h7_qspi_flash.h`<br/>• `modules/ST/soc/stm32/h7/native/chip/typed/{stm32h7_qspi_dual.h,stm32h7_qspi_flash.c}`<br/>• `modules/ST/soc/stm32/h7/native/chip/{stm32h7xx_hal_conf.h,CMakeLists.txt}`（合并 `OSPI \|\| QSPI` `HAL_MDMA` 守卫）<br/>• `nuttx/drivers/typed/tests/test_qspi_dual_geom.c` | `QSPI-WP1`（锁定配置结构体字段） | Host Clang `-fsanitize=address,undefined` `test_qspi_dual_geom` + `test_mtd_xip` 全绿；驱动严格 `-Wall -Wextra -Werror` |
| **`QSPI-WP3`** | **`ics-stm32h743xi` 接线、通用 `mtd_test`、产物断言更新与双板联调验证**<br/>• `modules/ICS/boards/ics-stm32h743xi/{module.json,devicetree/board.cs,configs/nsh.csconfig}`<br/>• `apps/testing/typed_mtd_test/{CMakeLists.txt,CSConfig.cs,Kconfig,Make.defs,Makefile,typed_mtd_test_main.c}`<br/>• `nuttx/tools/CSConfig/Tests/BootArtifactsChecks.cs`（更新 L664 `h743Dtb.Length` `% 4 == 0`，锁定 H723 `31_096` / H723-B `8_044` 零字节变化） | `QSPI-WP1` + `QSPI-WP2` | `ics-stm32h743xi` 与 `ics-stm32h723zg` 双板 Ninja 全绿（0 warning）；`BootArtifactsChecks` 全绿；`.su` 复核单帧 `<= 160 B`；Gate B 独立设计评审委员会复审 `>= 9.0/10 APPROVE`；H743 实板 `mtd_test info/rw/unaligned/xip` 全通 |

---

## 8. 已锁定核心设计决策摘要（Locked Decisions）

1. **零新外设族、零内核改动**：完全接入既有 `OS_FAMILY_MTD = 4u`、MPU R12、`RCC_PERIPHCLK_QSPI`、`H743PinAfData` 与 `QuadNorSpec`，内核与 CSConfig 通用层 0 行修改；`Stm32H7LineProfile.HasQuadspi` 实现零耦合跨子系列隔离。
2. **代数接线类型 `QspiFlashWiring`（`Bank1`/`Bank2`/`DualFlash`）**：编译期消灭非法单/双 Bank 引脚组合；板级只填单颗 `W25qxx.W25Q256JV`，Host 自动推导 Dual-Flash 64 MB / 8 KB / 128 KB / 512 B 逻辑几何、分频（≤ 133 MHz DS12110 上限）、CSHT、`FSIZE = log2(total_bytes) ∈ [20..27]`（容量封顶 `128 MiB`）与 `QUADSPI` 内存窗口。
3. **100% HAL-First + 完整 Dual-Flash / `ES0392` / `HAL_QSPI_Abort` 闭环**：严守官方 `HAL_QSPI_*` + `stm32h7_ll_bus_clock_control`（经 `stm32h7_find_rcc_config(dev)` 查表，零裸寄存器写）；6 B 交织 JEDEC 双片核验、2 B `WRSR2` 防栈越界与 Bank 2 污染、`HAL_QSPI_AutoPolling_IT` 双片 `Mask=0x0101` 零忙等、奇偶非对齐读写透明适配（non-ECC NOR `0xFF` 无损填充）、统一 `qspi_recover_abort()` + `qspi_leave_mem_mapped()` 根治 `HAL_QSPI_Abort()` 状态门控与空读不离 MM 缺陷（覆盖 `xip_exit()` 与 `xip_enter()` 回滚）。
4. **全链路可测性**：纯 C 零 HAL 防御规划头 `stm32h7_qspi_dual.h` 在 Host Clang ASan/UBSan 下穷举双片非对齐/零长/溢出边界；通用 `mtd_test`（动态末扇区默认偏移）覆盖 `info`/`rw`/`unaligned`/`xip` 与 1 MB XIP 带宽实测。
