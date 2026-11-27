# ADR-001：CSConfig 通用开源底座与 NuttX 宿主插件彻底解耦

- **状态**：已采纳并落地（WP2、WP8）
- **关联决策**：[v2-requirements.md](../v2-requirements.md) §5.0、§5.7

## 背景

重构前的配置与设备树工具将求解引擎、FDT 序列化与 NuttX Kconfig/强类型驱动表拼接耦合在同一批程序集内，既阻碍配置工具独立演进复用，也让硬件生成逻辑散落在字符串拼接中。

## 决策

1. 将 `nuttx/tools/CSConfig/` 划分为六个零 NuttX 耦合的通用开源模块：`CSConfig.Config`、`CSConfig.Hardware`、`CSConfig.Codegen`、`CSConfig.Hosting`、`CSConfig.Cli`、`CSConfig.Wpf`。
2. 所有 NuttX 专有规则（`BoardTreeLoader`、外设族包 `UartFamily`/`SpiFamily`/`MtdFamily`、`TypedFirmwareEmitter`、`DevicesHeaderEmitter`、`FirmwareLayoutEmitter`、`FirmwareFingerprintEmitter`、DEC-8 驱动符号注入与 `.config`/`config.h` 导出）统一收敛至 `Hosts/NuttX` 插件。
3. 通用代码生成器只接收强类型 `CValue` AST（`CInt`、`CBool`、`CStruct`、`CArray`、`CIdent`、`CRef`）并输出指定成员初始化器，禁止生成任何 C 函数体。
4. 收敛为单一工作区格式（`FormatVersion: 2`），保留 `if (Symbols.X.Value)` 与 `BranchBinder` 编译转换机制及 `convert.py --sync-upstream` 同步能力。

## 后果

- `Tests/check_architecture_boundaries.py` 同时校验源码与编译后 PE 元数据引用，保证通用层零 NuttX 耦合。
- 新增外设族或片外器件包无需触碰 `Config`、`Hardware`、`Codegen` 任一通用模块。
