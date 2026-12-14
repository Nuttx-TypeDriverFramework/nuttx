# ADR-002：纯标准 FDT `.dtb` 引导、编译期时钟结构体与单固件多板预留机制

- **状态**：已采纳并落地（WP2、WP3、WP5、WP6、WP9；2026-11-29 修订删除定长前置头，收敛为纯标准 FDT + 编译期时钟 C 结构体）
- **关联决策**：DEC-1、DEC-6～8、DEC-13～15

## 背景

一套固件需要在主控与系统时钟树不变的前提下适配多块硬件修订版或衍生板（不同接线、不同外设组合与片外器件）。同时：

1. `.dtb` 应当是纯粹、正交的标准扁平设备树（FDT `0xd00dfeed`），只描述设备实例、总线挂接、资源引用、别名与内存窗口；在 `.dtb` 前拼接定长二进制时钟/早期串口引导头会让设备树文件格式与特定启动阶段硬件耦合（例如未来动态或按需加载纯外设子图设备树时不应携带定长时钟块）。
2. MCU 复位早期（Stage 0）在未开启 PLL、未初始化 D-Cache 与内核线程前即可由固件编译期生成的强类型 C `const` 结构体直接配置 PLL 时钟树与早期调试轮询串口（无需 `DT_` 宏，也不在早期盲区触碰外部 Flash DTB）。

## 决策

1. **100% 纯标准 FDT（`0xd00dfeed`）`.dtb` 二进制格式**：
   - 彻底删除定长前置二进制头与 `.dtb` 内的时钟属性；`PlatformDtbWriter` 直接经 `DtbWriter` 输出字节偏移 `0` 即为大端 `OS_DTB_FDT_MAGIC`（`0xd00dfeed`）的标准 FDT。
   - 根节点 `/` 携带跨二进制契约属性 `format-version`（`OS_DTB_FORMAT_VERSION`）、整包 IEEE `crc32`（计算时将该 4 字节槽位清零）与 32 字节 `firmware-fingerprint`，子节点描述 `memory-windows`、`chosen`、`aliases`、`providers` 与 `devices`。
2. **PLL 时钟树与 Stage 0 早期串口生成为强类型 C `const` 结构体**：
   - SoC 包遵循 `CSConfig` 开源边界，仅通过 `IChip.BuildFirmwareObjects` / `IClockPlan.BuildFirmwareObject` 返回结构化 `CObjectDecl`（`CValue`），绝不拼接 C 代码字符串，也不生成 `DT_` 宏。
   - `TypedFirmwareEmitter` 将主板系统时钟参数（含跨主板与衍生板一致性校验后的外设时钟源复用选择）生成为 `typed_firmware.c` 中的 `const stm32h7_clock_config_t g_stm32h7_clock_config`，并将可选的早期轮询调试串口生成为 `const stm32h7_early_uart_config_t g_stm32h7_early_uart_config`。
   - Stage 0（`stm32h7_start.c`）直接读取 `&g_stm32h7_clock_config` 与 `&g_stm32h7_early_uart_config` 完成供电握手、PLL 锁定、MPU/I-Cache/D-Cache 使能与早期串口输出，并通过 `os_platform_set_memory_init_hook` / `os_platform_set_early_retire_hook` 注册芯片生命周期钩子，全程零外部 Flash DTB 访问。
3. **单 `BoardDefinition` + `DerivedBoard<T>` + DEC-8 驱动推导**：
   - 主板 `board.cs` 统一承载 `Clock`、基线设备、`Firmware.Dtb`、`Firmware.AlsoSupport` 与 `Firmware.OptionalAliases`；`DerivedBoard<T>` 密封继承主板的 `Firmware` 与 `Clock`（禁止衍生板遮蔽或篡改），只声明设备拓扑、别名与 `Chosen` 差异；Host 构建期跨主板与全部衍生板校验共享外设时钟源复用无冲突。标准单板包仅含 `board.cs`、可选 `derived/*.cs`、`configs/<profile>.csconfig` 与链接脚本，零手写 `.c` 启动胶水。
   - 固件收录的驱动集合严格等于主板显式设备驱动并上 `Firmware.AlsoSupport`（DEC-8），自动推导只读无提示符号（如 `OS_UART`、`STM32H7_UART`、`OS_SPI`、`STM32H7_SPI`、`OS_MTD`、`W25QXX`、`OS_DMA`）并在 menuconfig 显示来源。
4. **线程态标准化启动流水线、不可信标准 FDT 校验回退与分级启动**：
   - 框架 `boot.c` 芯片无关地统一实现 `board_late_initialize`（调用 `os_platform_boot_late`），严格按“先 SoC 内存拓扑/MPU 实况核验（`stm32h7_memory_initialize`）→ `os_platform_boot_partition`（内部调用 `os_dtb_check` 与 `os_platform_boot` 校验外部标准 FDT、同步解码内存窗口并执行 Stage 10..60 父先子后 probe）→ `os_console_late_initialize` 控制台平滑交接 → `stm32h7_early_uart_retire_unclaimed` 退役未认领早期串口 → `[TYPED-BOOT]` 日志与可选弱钩子 `os_board_late_hook`”顺序推进。
   - 若外部 Flash 分区全 `0xFF` 未烧录、CRC 损坏、指纹不匹配（置 `OS_BOOT_FLAG_FINGERPRINT_MISMATCH`）或节点解码越界，自动回退至固件内嵌默认标准 FDT `g_os_default_dtb` 并置 `OS_BOOT_FLAG_FALLBACK_DTB`，同时通过已点亮的早期串口输出明确诊断；若必需设备在硬件 `probe` 阶段失败则拒绝启动并报错。

## 后果

- `.dtb` 回归 100% 纯净标准 FDT（`0xd00dfeed`），彻底解耦设备拓扑数据与 MCU 系统时钟/Stage 0 早期引导实现。
- 同一份 `nuttx.hex` 配合主板 `ics-stm32h723zg.dtb` 与衍生板 `ics-stm32h723zg-b.dtb` 即可切换串口别名映射并按需激活预留的 `SPI4` + `W25Qxx`。
- 彻底移除了定长前置引导头、基于链接段扫描的旧驱动自注册机制与单 ELF 内的运行时 ABI 版本握手头。
