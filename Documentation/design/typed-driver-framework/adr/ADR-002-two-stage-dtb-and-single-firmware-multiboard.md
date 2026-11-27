# ADR-002：两段式 `.dtb` 引导与单固件多板预留机制

- **状态**：已采纳并落地（WP2、WP3、WP5、WP6、WP9）
- **关联决策**：DEC-1、DEC-6～8、DEC-13～15

## 背景

一套固件需要在主控与核心外设族不变的前提下适配多块硬件修订版或衍生板，同时 MCU 复位早期在未开启 PLL、未初始化 D-Cache 与串口前就需要确定时钟树与早期控制台引脚，不能在汇编/早期 C 环境解析可变长 FDT。

## 决策

1. **两段式 `.dtb` 二进制格式**：前置 224 字节小端定长头 `os_dtb_early_header`（含 `OS_DTB_EARLY_MAGIC`、整包 CRC32、`OS_DTB_FORMAT_VERSION`、32 字节固件指纹、定长时钟参数块与早期串口参数块），紧接标准大端 FDT（`0xd00dfeed`）。
2. **Stage 0 定长直读与内嵌默认 DTB 兜底**：`stm32h7_start.c` 在配置 PLL 与 Cache 前调用 `os_dtb_early_header_valid` 校验外部 Flash 分区 DTB；若分区为空、CRC 损坏或固件指纹不匹配，自动回退至固件内嵌默认 DTB 并记录 `OS_BOOT_FALLBACK_DTB`。
3. **单 `BoardDefinition` + `DerivedBoard<T>` + DEC-8 驱动推导**：
   - 主板 `board.cs` 统一承载基线设备、`Firmware.Dtb`、`Firmware.AlsoSupport` 与 `Firmware.OptionalAliases`；删除独立的 `product.cs`、`BuiltIn` 模式及 `ConfigName` 分支。
   - 固件收录的驱动集合严格等于主板显式设备驱动并上 `Firmware.AlsoSupport`（DEC-8），自动推导只读无提示符号（如 `OS_UART`、`STM32H7_UART`、`OS_SPI`、`STM32H7_SPI`、`OS_MTD`、`W25QXX`、`OS_DMA`）并在 menuconfig 显示来源。
4. **Stage 1 全量解码与分级启动**：`os_platform_boot` 对照生成在 `typed_firmware.c` 中的 `os_dtb_field_desc` 解码表校验并填充静态池，按 `os_init_level`（10..60）与父节点 `OS_DEVICE_STATE_READY` 门控顺序执行 `OS_DRIVER` 的 `probe`。

## 后果

- 同一份 `nuttx.hex` 配合主板 `board.dtb` 与衍生板 `ics-stm32h723zg-b.dtb` 即可切换串口别名映射并按需激活预留的 `SPI4` + `W25Qxx`。
- 彻底移除了基于链接段扫描的旧驱动自注册机制与单 ELF 内的运行时 ABI 版本握手头。
