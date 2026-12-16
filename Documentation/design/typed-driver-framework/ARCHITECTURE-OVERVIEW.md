# 强类型驱动框架与可执行设备树架构概要（v2）

本文档概述 v2 重构完成后的端到端架构、模块边界与开发工作流。权威宪章与规范性条款以 [PRODUCT-ARCHITECTURE.md](PRODUCT-ARCHITECTURE.md) 与 [v2-requirements.md](v2-requirements.md) 为准，公开 C 符号清单见自动生成的 [API-INDEX.md](API-INDEX.md)。

---

## 1. 四大自研支柱与上游锚点

1. **开源通用 Host 配置与硬件建模底座（`nuttx/tools/CSConfig/`）**
   - 六个通用程序集（`Config`、`Hardware`、`Codegen`、`Hosting`、`Cli`、`Wpf`）不包含任何 NuttX 专有业务或字符串，由 `check_architecture_boundaries.py` 在源码与 PE 元数据两级强制门禁。
   - `Hosts/NuttX` 插件实现 NuttX 专有的设备树加载（`BoardTreeLoader`）、完整 26 个外设族的注册表与契约（`NuttXFamilyRegistry`，覆盖通信与网络 `UartFamily`/`SpiFamily`/`I2cFamily`/`CanFamily`/`EthFamily`、存储 `MtdFamily`/`BlockFamily`、复合 USB 栈 `UsbDevFamily`/`UsbSerialFamily`/`UsbBulkFamily`/`UsbMscFamily`/`UsbNetFamily`、数字/模拟 I/O `GpioFamily`/`PwmFamily`/`TimerFamily`/`AdcFamily`/`AdcStreamFamily`/`DacFamily`、图形与输入 `DisplayFamily`/`Gfx2dFamily`/`JpegFamily`/`InputFamily` 及系统设施 `RtcFamily`/`WdtFamily`/`CrcFamily`/`RngFamily`，外加非族基础设备 `NoneFamily`）、纯标准 FDT（`0xd00dfeed`）DTB 生成（`NuttXDtbEmitter`）、零静态设备池的只读固件注册表/解码元数据与编译期时钟/早期串口 C 结构体生成（`TypedFirmwareEmitter`、`DevicesHeaderEmitter`、`FirmwareLayoutEmitter`、`FirmwareFingerprintEmitter`、`OnChipHeapSpecEmitter`）与 DEC-8 驱动符号推导（`BoardProfiles`）。
2. **单固件多板、编译期时钟 C 结构体与纯标准 FDT `.dtb` 引导（DEC-1、DEC-6～8、DEC-13～15）**
   - 一份固件由主板 `BoardDefinition`（`IcsStm32H723ZgBoard`）定义系统时钟方案 `Clock`、基线设备、DTB Flash 分区、`Firmware.AlsoSupport` 预留驱动及 `Firmware.OptionalAliases`。
   - 衍生板通过 `DerivedBoard<T>`（`IcsStm32H723ZgBoardB`）继承主板的 `Firmware` 与 `Clock`，声明设备拓扑差异（如交换 `debug`/`modbus` 别名、挂载 `Spi` 与片外 `W25qxx`），共享同一份固件镜像并各自产出独立的 `<board>.dtb` 与 `<board>-dtb.hex`。
   - 每个 `.dtb` 均为 **100% 纯标准大端 FDT（`0xd00dfeed`）**，仅描述设备拓扑、总线资源、别名、`chosen` 与内存窗口（根节点含 `format-version`、`crc32`、`firmware-fingerprint`），绝不嵌入定长引导头或 PLL 时钟树参数。
   - PLL/系统时钟参数（`g_stm32h7_clock_config`）与可选的早期轮询串口参数（`g_stm32h7_early_uart_config`）由 `TypedFirmwareEmitter` 直接生成为强类型 `const` C 结构体编入 `typed_firmware.c`。Stage 0（`stm32h7_start.c`）直接读取上述编译期 C 结构体完成配 PLL、开 MPU/Cache、点亮早期串口并向平台框架注册芯片生命周期钩子（`os_platform_set_memory_init_hook`、`os_platform_set_early_retire_hook`），零早期 Flash DTB 访问；进入内核后由框架统一提供的 `board_late_initialize`（`boot.c` → `os_platform_boot_late`）按严格因果顺序执行：先完成 SoC 内存与 MPU/SCB 实况核验（`stm32h7_memory_initialize`），再调用 `os_platform_boot_partition` 完整校验外部 Flash 分区标准 FDT（若分区为空、CRC 损坏、固件指纹不匹配或内存窗口核验失败则自动回退至固件内嵌 `g_os_default_dtb` 并置 `OS_BOOT_FLAG_FALLBACK_DTB`）、同步解码窗口并按 `os_init_level` 六级父先子后顺序完成 probe，随后执行 `os_console_late_initialize` 控制台平滑交接、退役未认领早期串口资源（`stm32h7_early_uart_retire_unclaimed`）、输出启动诊断横幅并调用可选弱扩展钩子 `os_board_late_hook`。
3. **零 `void*` 强类型 C11 驱动、完整 26 外设族目录与核心运行时原语（`nuttx/include/nuttx/typed/`、`nuttx/drivers/typed/`）**
   - 完整落地 `os_family_kind` 全部 26 个外设族（通信与网络 `OS_FAMILY_UART`/`OS_FAMILY_SPI`/`OS_FAMILY_I2C`/`OS_FAMILY_CAN`/`OS_FAMILY_ETH`；存储双轨 `OS_FAMILY_MTD`/`OS_FAMILY_BLOCK`；复合 USB 设备栈 `OS_FAMILY_USB_DEV`/`OS_FAMILY_USB_SERIAL`/`OS_FAMILY_USB_BULK`/`OS_FAMILY_USB_MSC`/`OS_FAMILY_USB_NET`；数字与模拟 `OS_FAMILY_GPIO`/`OS_FAMILY_PWM`/`OS_FAMILY_TIMER`/`OS_FAMILY_ADC`/`OS_FAMILY_ADC_STREAM`/`OS_FAMILY_DAC`；人机与图形媒体 `OS_FAMILY_DISPLAY`/`OS_FAMILY_GFX2D`/`OS_FAMILY_JPEG`/`OS_FAMILY_INPUT`；系统设施 `OS_FAMILY_RTC`/`OS_FAMILY_WDT`/`OS_FAMILY_CRC`/`OS_FAMILY_RNG`，外加 `OS_FAMILY_NONE` 基础设备）及两大跨族核心原语：零 VFS、零堆、强类型 $O(1)$ 侵入式多路等待引擎 `os_waitset`（`<nuttx/typed/waitset.h>`、`<nuttx/typed/waitset_adapters.h>`、`drivers/typed/core/waitset.c`）与跨图形/显示/编解码共享像素缓冲抽象 `os_surface`（`<nuttx/typed/surface.h>`）。
   - 所有对外应用句柄（如 `os_uart`、`os_spi`、`os_mtd`、`os_block`、`os_usb_dev`、`os_gpio`、`os_display` 等）均为携带 16 位代际号（generation）的 32 位值类型，关闭后旧句柄立即失效；公开应用头文件（`nuttx/include/nuttx/typed/*.h`）绝不暴露内核锁或信号量类型，内核带截止时间信号量等待原语统一收敛于后端专用头 `<nuttx/typed/backend/sync.h>`（`os_typed_sem_wait_deadline`、`os_typed_sem_drain`，仅供内核外设族/协议核与树外芯片驱动使用）。
   - 字节缓冲统一使用 `uint8_t *` / `const uint8_t *`；后端接口（如 `os_uart_backend`、`os_spi_backend`、`os_mtd_backend`、`os_block_backend`、`os_sdmmc_slot` 等）与中断事件监听器（如 `os_uart_listener`、`os_block_listener`、`os_irq_listener`、`stm32h7_dma_listener` 等）一律采用侵入式结构体与 `OS_CONTAINER_OF` 还原上下文，公开与后端头文件零 `void*`。
   - 点对点外设（`os_uart`）采用单会话独占与极简 `open → send / read → close` 模型，每个端口在统一动态 `os_dtb_bundle` 解码阶段按需分配单一路 Cache-Line 对齐循环接收环（支持 `ringBytes: 0` 纯发送端口零开销），`os_uart_open` 自动启动硬件循环 DMA 或中断接收，`os_uart_read` 在锁外按行 `Invalidate` 并单次拷入调用者任意缓冲区；共享总线（`os_spi`、`os_i2c`）支持同一总线下多从机并发会话、片选/地址冲突拦截与按事务互斥仲裁（`os_spi_transfer`、`os_spi_transfer_seq`）。
   - 存储子系统实行清晰双轨边界：裸 NOR/NAND Flash（如 `W25Qxx`）走 `OS_FAMILY_MTD`（`<nuttx/typed/mtd.h>`）；自带内部 FTL 的托管块介质（SD/microSD/eMMC）直走 `OS_FAMILY_BLOCK`（`<nuttx/typed/block.h>`）与芯片无关 SD v2.0 / eMMC v4.51/v5.1 协议状态机 `os_sdmmc_slot`（`CONFIG_OS_SDMMC`，`<nuttx/typed/backend/sdmmc.h>`）。`OS_FAMILY_BLOCK` 在族层内建 512B 扇区对齐动态 Bounce 引擎（`CRefStorage` 按需从片上 DMA 堆分配）、单调 `media_generation` 热插拔代际围栏及强类型 `os_block` 会话与 VFS 会话的严格互斥；对于声明了非空 `vfs_path`（如 `/dev/sd0`）的实例，由薄桥接层 `block_vfs.c` 调用上游 `register_blockdriver` / `unregister_blockdriver` 无缝对接 `fs/fat`（`nuttx/fs/` 自身零改动）。
   - 复合 USB 设备栈支持单控制器组合 `OS_FAMILY_USB_DEV` 与多类功能（`OS_FAMILY_USB_SERIAL`、`OS_FAMILY_USB_BULK`、`OS_FAMILY_USB_MSC`、`OS_FAMILY_USB_NET`），其中 `OS_FAMILY_USB_NET` 与 `OS_FAMILY_ETH` 共用统一网络设备薄桥 `netdev_bridge.c` 接入上游 TCP/IP 协议栈（`nuttx/net/` 零改动）。
   - 强类型设备统一位于 `/dev/typed/` 命名空间下，VFS 由 `fs_typed_namespace.c` 守卫禁止普通驱动抢占该前缀；`/dev/console` 由 `console.c` 保留完整 TTY 行规程并通过传输无关契约 `os_console_transport_ops`（`<nuttx/typed/backend/console_transport.h>`）桥接底层字节流，当前由 `g_os_uart_console_ops`（`uart_console.c`）与 `g_os_usb_serial_console_ops`（`usb_serial.c`）共同实现。
4. **全可缓存内存、内核全托管 DMA 与 Cache Line 安全层（`<nuttx/typed/dma.h>`、[ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)）**
   - 芯片模型（`PartSelection`）与板级 `ExternalMemoryWindows` 完整导出总线主控掩码与片上/片外物理内存窗口（`os_memory_window`），启动期先按 ST AN4838 配置 Cortex-M7 MPU 背景保护表再开启 I/D-Cache，由 `stm32h7_memory_initialize` 结合 `SCB`/`MPU` 硬件寄存器安全核验生效 Cache 策略。
   - 全片保持标准可缓存内存布局（无需在链接脚本中划分专门的 Non-Cacheable 专区），统一依靠目标芯片 Cache Line（编译期 `CONFIG_OS_DCACHE_LINE_BYTES` / 运行期 `os_dma_cache_line_bytes()`）独占对齐（`OS_CACHE_ALIGNED`）与显式 D-Cache `Clean` / `Invalidate` 保证一致性；传输模式（`Poll` / `Irq` / `Dma`）由 `board.cs` 静态声明（应用 API 零感知），内核外设族层全权托管模式分流、微包 `Poll` 快径、Cache 维护与按 `os_dma_cache_line_bytes()` 对齐的内部 Bounce 分片兜底，芯片适配层以控制面 HAL + 数据面 LL（`stm32h7_dma` + `LL_*`）对接原厂库。

---

## 2. 树外模块解耦边界

| 模块路径 | 类型 | 职责与边界 |
|---|---|---|
| `modules/ST/soc/stm32/h7/` | `SOC` | 三层芯片与引脚/时钟物理模型（`PartSelection`、`ChipPin`、`H723ClockPlan`，含独立 `PLL2R` SDMMC 内核时钟）、4 个共享 Provider（`stm32h7_rcc`、`stm32h7_gpio`、`stm32h7_irq`、`stm32h7_dma`）及芯片外设驱动（`stm32h7_uart_driver`、`stm32h7_spi_driver`、`stm32h7_sdmmc_driver`）。Host 节点只返回结构化 `CValue`。 |
| `modules/Memory/devices/w25qxx/` | `DRIVER` | 与芯片完全解耦的片外 NOR Flash 器件包（`W25qxx`、`w25qxx_driver`）。仅依赖 `IPin`、`ISpiBus`、`<nuttx/typed/spi.h>` 与 `<nuttx/typed/backend/mtd.h>`，零芯片头文件或 HAL 依赖。 |
| `modules/ICS/boards/ics-stm32h723zg/` | `BOARD` | 主板 `devicetree/board.cs`（含 `USART1`/`USART2`、独立 `PLL2R = 200 MHz` 驱动的 `SDMMC2` `sd0` / `OS_ALIAS_SDCARD` / `/dev/sd0` 及预留 `SPI`/`W25Qxx`）、衍生板 `devicetree/derived/board_b.cs`、原生 JSON 基线 `configs/nsh.csconfig` 与多域链接脚本 `native/scripts/flash.ld`（纯声明式标准单板包零 `CMakeLists.txt`、零手写 `.c` 源文件、零芯片头文件引用）。 |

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
