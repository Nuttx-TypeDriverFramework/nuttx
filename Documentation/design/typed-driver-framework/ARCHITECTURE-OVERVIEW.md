# 强类型驱动框架与可执行设备树架构概要（v2）

本文档概述 v2 重构完成后的端到端架构、模块边界与开发工作流。权威宪章与规范性条款以 [PRODUCT-ARCHITECTURE.md](PRODUCT-ARCHITECTURE.md) 与 [v2-requirements.md](v2-requirements.md) 为准，公开 C 符号清单见自动生成的 [API-INDEX.md](API-INDEX.md)。

---

## 1. 四大自研支柱与上游锚点

1. **开源通用 Host 配置与硬件建模底座（`nuttx/tools/CSConfig/`）**
   - 六个通用程序集（`Config`、`Hardware`、`Codegen`、`Hosting`、`Cli`、`Wpf`）不包含任何 NuttX 专有业务或字符串，由 `check_architecture_boundaries.py` 在源码与 PE 元数据两级强制门禁。
   - `Hosts/NuttX` 插件实现 NuttX 专有的设备树加载（`BoardTreeLoader`）、外设族契约（`UartFamily`、`SpiFamily`、`MtdFamily`）、两段式 DTB 生成、固件静态池生成（`TypedFirmwareEmitter`、`DevicesHeaderEmitter`、`FirmwareLayoutEmitter`、`FirmwareFingerprintEmitter`）与 DEC-8 驱动符号推导（`BoardProfiles`）。
2. **单固件多板与两段式 `.dtb` 引导（DEC-1、DEC-6～8、DEC-13～15）**
   - 一份固件由主板 `BoardDefinition`（`IcsStm32H723ZgBoard`）定义基线设备、DTB Flash 分区、`Firmware.AlsoSupport` 预留驱动及 `Firmware.OptionalAliases`。
   - 衍生板通过 `DerivedBoard<T>`（`IcsStm32H723ZgBoardB`）声明拓扑差异（如交换 `debug`/`modbus` 别名、挂载 `Stm32H7Spi` 与片外 `W25qxx`），共享同一份固件镜像并各自产出独立的 `<board>.dtb` 与 `<board>-dtb.hex`。
   - 每个 `.dtb` 前置 224 字节小端定长引导头 `os_dtb_early_header`（含魔数 `OS_DTB_EARLY_MAGIC`、整包 CRC32、32 字节固件指纹、早期时钟与早期串口参数块），后接标准大端 FDT（`0xd00dfeed`）。
   - Stage 0（`stm32h7_start.c`）在开 PLL 与 Cache 前只做定长 `os_dtb_early_header_valid` 校验，失败时自动回退至固件内嵌默认 DTB 并置 `OS_BOOT_FALLBACK_DTB`；进入内核后由 `os_platform_boot` 一次性解码 FDT 到静态池并按 `os_init_level` 六级顺序与父子门控完成 probe。
3. **零 `void*` 强类型 C11 驱动与外设族契约（`nuttx/include/nuttx/typed/`、`nuttx/drivers/typed/`）**
   - 应用句柄（`os_uart`、`os_spi`、`os_mtd`）均为携带 16 位代际号（generation）的 32 位值类型，关闭后旧句柄立即失效。
   - 字节缓冲统一使用 `uint8_t *` / `const uint8_t *`；后端接口（`os_uart_backend`、`os_spi_backend`、`os_mtd_backend`）与中断事件监听器（`os_uart_listener`、`os_irq_listener`、`stm32h7_dma_listener`）一律采用侵入式结构体与 `OS_CONTAINER_OF` 还原上下文，公开与后端头文件零 `void*`。
   - 点对点外设（`os_uart`）采用单会话独占与极简 `open → send / read → close` 模型，每个端口拥有来自静态池的单一路 Cache-Line 对齐循环接收环（支持 `ringBytes: 0` 纯发送端口零开销），`os_uart_open` 自动启动硬件循环 DMA 或中断接收，`os_uart_read` 在锁外按行 `Invalidate` 并单次拷入调用者任意缓冲区；共享总线（`os_spi`）支持同一总线下多从机并发会话、片选冲突拦截与按事务互斥仲裁（`os_spi_transfer`、`os_spi_transfer_seq`）。
   - 强类型设备统一位于 `/dev/typed/` 命名空间下，VFS 由 `fs_typed_namespace.c` 守卫禁止普通驱动抢占该前缀；`/dev/console` 由 `console.c` 保留完整 TTY 行规程并桥接到 `os_uart_read` + `os_uart_listener`。
4. **全可缓存内存、内核全托管 DMA 与 Cache Line 安全层（`<nuttx/typed/dma.h>`、[ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)）**
   - 芯片模型（`PartSelection`）与板级 `ExternalMemoryWindows` 完整导出总线主控掩码与片上/片外物理内存窗口（`os_memory_window`），启动期先按 ST AN4838 配置 Cortex-M7 MPU 背景保护表再开启 I/D-Cache，由 `stm32h7_memory_initialize` 结合 `SCB`/`MPU` 硬件寄存器安全核验生效 Cache 策略。
   - 全片保持标准可缓存内存布局（无需在链接脚本中划分专门的 Non-Cacheable 专区），统一依靠 32B Cache Line 独占对齐（`_Alignas`）与显式 D-Cache `Clean` / `Invalidate` 保证一致性；内核外设族层全权托管 `DMA` / `CPU` 分流、Cache 维护与内部 `_Alignas` Bounce 分片兜底，芯片适配层按显式 `cpu` / `dma` 双槽位以控制面 HAL + 数据面 LL（`stm32h7_dma` + `LL_*`）对接原厂库（握手控制面允许直接使用短轮询）。

---

## 2. 树外模块解耦边界

| 模块路径 | 类型 | 职责与边界 |
|---|---|---|
| `modules/ST/soc/stm32/h7/` | `SOC` | 三层芯片与引脚/时钟物理模型（`PartSelection`、`ChipPin`、`H723ClockPlan`）、4 个共享 Provider（`stm32h7_rcc`、`stm32h7_gpio`、`stm32h7_irq`、`stm32h7_dma`）及芯片外设驱动（`stm32h7_uart_driver`、`stm32h7_spi_driver`）。Host 节点只返回结构化 `CValue`。 |
| `modules/Winbond/devices/w25qxx/` | `DRIVER` | 与芯片完全解耦的片外 NOR Flash 器件包（`W25qxxNode`、`w25qxx_driver`）。仅依赖 `IPin`、`ISpiBus`、`<nuttx/typed/spi.h>` 与 `<nuttx/typed/backend/mtd.h>`，零芯片头文件或 HAL 依赖。 |
| `modules/ICS/boards/ics-stm32h723zg/` | `BOARD` | 主板 `devicetree/board.cs`、衍生板 `devicetree/derived/board_b.cs`、多域链接脚本 `native/scripts/flash.ld` 与启动入口 `board_init.c`。 |

---

## 3. 标准构建与检视命令

```powershell
cmake -S . -B build -G Ninja -DBOARD=ics-stm32h723zg
cmake --build build -t menuconfig
cmake --build build -t dtb
cmake --build build
build/tools/csconfig/csconfig.cmd decode-dtb build/dtb/ics-stm32h723zg.dtb
build/tools/csconfig/csconfig.cmd decode-dtb build/dtb/ics-stm32h723zg-b.dtb
```
