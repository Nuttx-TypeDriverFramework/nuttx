# 包清单、模块元数据与 CSConfig 配置统一重构方案（Delete-First / Masterwork）

> **文档状态**：**IMPLEMENTED (Batches 1–4 Complete)** — 定稿规范 v3（**1A + 2A + 3A + 6 项 Ruthless Purity 终极化简**已全量落地，Monorepo 与树外便携 ARM GCC 固件构建、Python/C#/WPF 自动化测试、文档同步及架构边界门禁全绿通过）  
> **目标路径**：`nuttx/Documentation/design/typed-driver-framework/designs/package-module-config-unification.md`  
> **遵循上位宪章**：[产品与系统架构总纲（v2）](../PRODUCT-ARCHITECTURE.md)、[v2 重构需求规格](../v2-requirements.md)、工作区 `AGENTS.md`（零向后兼容 / Delete-First / 最小化侵入上游 NuttX）

---

## 1. 现状诊断（带源码证据）

对工作区全部 6 个仓库（`nuttx`、`apps`、`modules/ST`、`modules/ICS`、`modules/Winbond`、`modules/Motorcomm`）以及 `ProjectInit/`、`ModuleSdk/`、`CSConfig/`、`CMakeLists.txt` 的全量审计表明，包发现、模块元数据、目录布局与配置基线存在 **5 处严重架构坏味道**。

### 1.1 坏味道一：双轨配置格式——745 行 Kconfig 文本 `defconfig` 与臃肿的 v4 JSON `product.csconfig` 割裂

尽管构建期已完全放弃 Kconfiglib 求值并转向 CSConfig，但自研板卡仍维护着 **745 行** Kconfig 文本基线文件（`modules/ICS/boards/ics-stm32h723zg/configs/nsh/defconfig` 与 `ics-stm32h743xi/configs/nsh/defconfig`）：

- **超过 400 行**为 `# CONFIG_XXX is not set` 噪音（默认值本即为 `n`），**超过 100 行**与 `CSConfig.cs` 默认值或 `board.cs` 硬件事实重叠，真正有意义的软件策略仅约 **80~120 项**；
- 为迁就文本 `defconfig` 及 `#include` 语法，代码库在 **6 处**重复扫描/展开/强检 `defconfig`：`module_catalog.py:125`、`NuttXConfigExporter.cs:48-122`、`NuttXSidecarProvider.cs:156-198`、`selected_input_dependencies.py:1-38`、`nuttx_module_preconfig.cmake:163-166` + `nuttx/CMakeLists.txt:141-221, 516-575`（在 `NUTTX_CSCONFIG_DIR` 模式下仍计算无用的 `_nuttx_module_config_changed` 并复制 `defconfig`）、以及 `board.cs:357` 的冗余 `Firmware.Baseline`（仅在 `BoardProfiles.cs:2108` 混入哈希，与实际基线双源脱节）；
- 与此同时，旧 v4 `product.csconfig` 用 Kconfig 字符串（`"y"`/`"n"`/`"4096"`）编码值，且把约 30,000 行全量求值快照硬塞进用户配置本体，同时 `UserConfig.cs` 还向 JSON 泄漏 CLR 反射类型名（含 `\u002B`）与 `members` 冗余数组。

### 1.2 坏味道二：`csconfig-package.json` 越权承载 `requires` 与依赖真相分裂

`modules/ICS/csconfig-package.json`（41 行）将依赖双写进 `requires` 消歧表，根因在于 `module.json` 缺少发布者命名空间前缀，导致无法在 `module.json` 内自包含地指向发布方模块；同时重复定义了 `modules[].id` 与冗长的 `formatVersion` / `manifest` 字段。

### 1.3 坏味道三：同一模块的“四套命名脑裂” + 22 个 CMake `find_package` 样板与冗余文件

当前同一模块同时维护 4 套互不统一的名字：

| 真实模块 | `ProjectInit` 坐标 (`pkg/id`) | CMake `find_package` 包名 | CMake 元数据 Target | CMake 原生库 Target |
|---|---|---|---|---|
| STM32H7 SoC | `ST/stm32h7` | `Stm32H7Soc` | `NuttxModule::Stm32H7Soc` | `Stm32H7::Native` |
| Winbond W25Qxx | `Winbond/w25qxx` | `WinbondW25qxx` | `NuttxModule::WinbondW25qxx` | `WinbondW25qxx::Native` |
| Motorcomm YT8512H | `Motorcomm/yt8512h` | `MotorcommYt8512h` | `NuttxModule::MotorcommYt8512h` | `MotorcommYt8512h::Native` |
| ICS H723 Board | `ICS/ics-stm32h723zg` | `IcsH723Board` | `NuttxModule::IcsH723Board` | `IcsH723Board::Native` |
| ICS H743 Board | `ICS/ics-stm32h743xi` | `IcsH743Board` | `NuttxModule::IcsH743Board` | `IcsH743Board::Native` |

伴生灾难：
- 全仓被迫维护 **22 个手写 CMake 打包样板**（15 个模块侧 `CMakeLists.txt` / `*Config.cmake.in` / `*BuildConfig.cmake.in` + 7 个 `nuttx/tools/ModuleSdk/` 文件），每次 configure 启动 **5 次子 CMake + 5 次 Python 回校**；
- `modules/ICS/boards/*/toolchains/arm-gnu.cmake` 仅 2 行转发上游默认工具链 `arch/arm/src/cmake/Toolchain.cmake`（`nuttx/CMakeLists.txt:740-741`）；
- 纯声明式板包维护两级零 `.c` 文件的 `CMakeLists.txt` + `native/board/CMakeLists.txt`；
- `WinbondW25qxxHost.csproj` 与 `MotorcommYt8512hHost.csproj` 写死 `..\..\..\..\..\nuttx\...` 相对路径，独立检出无法构建，而 `BoardTreeLoader.cs` 早已直接用 Roslyn 编译 `host/*.cs`；
- 根 `CMakeLists.txt:26-66` 硬编码 `ics-stm32h723zg` 与 4 个 `find_package`，无法自动发现 `ics-stm32h743xi`。

### 1.4 坏味道四：`module.json` 充斥冗余、重复与 v1 死字段

`module_metadata.py` 强制或允许 18 个字段，其中 `sdkAbi: 1` 违背同 ELF 零版本握手铁律、`sourceDir`/`socSourceRoot` 双写、`archId`/`chipId` 与 C# `IChip`（`hardware.cmake`）重复、`boardHeader`/`deviceTreeOutputs` 为 v1 死字段、`version` 与所属 `csconfig-package.json` 1:1 重复、`formatVersion` 在零向后兼容政策下纯属仪式噪声。

### 1.5 坏味道五：`ProjectInit` / `workspace.cmake` / `ConfigWorkspace.cs` / `Project.cmake.in` 接缝冗余与内部实现泄漏

1. `ConfigWorkspace.cs` 保留 `configure-selected` 与 `configure-workspace` 双轨路径；
2. 同一模块闭包连续序列化 3 次（`csconfig-inputs.json` → `csconfig-workspace.json` → `nuttx-selected-modules.cmake`）；
3. 便携工程 `Project.cmake.in` 无法直接编译固件，且将 **24 行内联 Python `sqlite3` 查表脚本**泄漏到每个客户项目的 Git 仓库中；
4. WPF `OpenForUserFile`（`PortableWorkspace.cs:12-56`）绕 4 层进程（C# → `cmake` → Python ×2 → 第二个 `CSConfig.Cli.exe`）。

---

## 2. 核心设计原则（Masterwork 极简纯度标准）

1. **单一发布者规范身份与正交边界**：模块在 `module.json` 中声明全局唯一 `id`（`<PackageId>.<lowercase-slug>`），`package.id` 作为强制命名空间前缀，版本直接继承自所属 `csconfig-package.json`（一仓一包一版本）；与 `BoardDefinition.Name`（硬件板名）职责严格正交（见 §4.1.2）。
2. **一文件一不可替代职责，内容零仪式噪声**：删除全部无意义的 `formatVersion`、重复 `version`、CMake `find_package` 样板、空壳板级 `CMakeLists.txt`、复制粘贴工具链、子目录重复 `.gitignore` 与失效相对路径 `.csproj`。
3. **`csconfig-package.json` 纯目录索引**：只声明包自身身份与模块目录路径数组——**零 `requires`、零 `formatVersion`、零 `/module.json` 尾缀重复**。
4. **原生类型 JSON `.csconfig` 配置统一**：彻底消灭自研 `modules/` 下的文本 `defconfig` 与 Kconfig `"y"`/`"n"`/`"4096"` 字符串；`configs/<profile>.csconfig` 与 `product.csconfig` 均采用原生 JSON 类型（`true`/`false`/`4096`/`"0x..."`/`"nsh"`）、零 CLR 反射名、零 `\u002B`、零 `members`、零 30,000 行内嵌快照（完整诊断快照分离至临时产物 `build/config-snapshot.json`）。
5. **零内部实现泄漏 + 零新增 NuGet 离线构建**：客户项目 `CMakeLists.txt` 仅需 ~5 行调用 `csconfig_project(...)`，绝不暴露 SQLite 表名或注册表路径；WPF 便携恢复单次调用 `project.py resolve`，零新增 NuGet。
6. **Delete-First 零兼容层 + 上游 NuttX 零缩进最小侵入**：`nuttx/boards/sim/` 原封不动；保留上游 `Kconfig` 与 `convert.py --sync-upstream`；`nuttx/CMakeLists.txt` 采用零缩进守卫并净减行。

---

## 3. 新规范 Schema 与三大模块目录终极瘦身

### 3.1 `csconfig-package.json`（纯目录索引，无 `formatVersion`、无 `requires`）

- `id` 约束为 `^[A-Za-z][A-Za-z0-9_-]*$`（**禁止含 `.`**）。
- `version` 为本包及包内全部模块的唯一 SemVer 版本真相源。
- `displayName` 可选，省略时默认等于 `id`。
- `modules` 为**纯模块目录相对路径数组**（解析器自动拼接 `/module.json`）；`kernel` 与 `apps` 包省略 `modules`。

#### Before（`modules/ICS/csconfig-package.json`，41 行）

```json
{
  "formatVersion": 1,
  "kind": "modules",
  "id": "ICS",
  "version": "1.0.0",
  "displayName": "ICS Boards",
  "modules": [
    {
      "id": "ics-stm32h723zg",
      "manifest": "boards/ics-stm32h723zg/module.json",
      "requires": {
        "NuttxModule::Stm32H7Soc": { "package": "ST", "id": "stm32h7" },
        "NuttxModule::WinbondW25qxx": { "package": "Winbond", "id": "w25qxx" },
        "NuttxModule::MotorcommYt8512h": { "package": "Motorcomm", "id": "yt8512h" }
      }
    },
    {
      "id": "ics-stm32h743xi",
      "manifest": "boards/ics-stm32h743xi/module.json",
      "requires": {
        "NuttxModule::Stm32H7Soc": { "package": "ST", "id": "stm32h7" },
        "NuttxModule::WinbondW25qxx": { "package": "Winbond", "id": "w25qxx" }
      }
    }
  ]
}
```

#### After（`modules/ICS/csconfig-package.json`，10 行）

```json
{
  "kind": "modules",
  "id": "ICS",
  "version": "1.0.0",
  "displayName": "ICS Boards",
  "modules": [
    "boards/ics-stm32h723zg",
    "boards/ics-stm32h743xi"
  ]
}
```

其余 5 个仓同理：`ST`（`"modules": ["soc/stm32/h7"]`）、`Winbond`（`"modules": ["devices/w25qxx"]`）、`Motorcomm`（`"modules": ["devices/yt8512h"]`）、`NuttX-ICS`（`kind: "kernel"`）、`NuttX-Apps`（`kind: "apps"`），全部删除 `formatVersion`。

---

### 3.2 `module.json`（极简自包含，4~9 行）

#### 逐字段审计与删留总表（现行 18 字段 → 核心 2~3 字段 + 可选覆写）

| 现行字段 | 处置 | 新规范与默认约定 |
|---|---|---|
| `formatVersion` | **直接删除** | 零向后兼容；解析器靠必填键集与严格键白名单直接校验 |
| `target` | **删除 → `id`** | 单一发布者规范 ID（如 `"ST.stm32h7"`）；`driver`/`service` 的 CMake 库目标自动推导为 `<Vendor>::<Name>`（如 `Winbond::w25qxx`） |
| `kind` | **保留（小写枚举）** | `"soc" \| "board" \| "driver" \| "service"` |
| `version` | **直接删除** | 1 仓 = 1 包 = 1 版本，直接继承自所属 `csconfig-package.json` 的 `version`（仅脱包单测时可由测试夹具传入） |
| `sdkAbi` | **直接删除** | 同 ELF 源码编译，零伪版本握手 |
| `nativeTarget` | **直接删除** | `soc`→`arch`、`board`→`board`、`driver`/`service`→自动推导 `<Vendor>::<Name>` |
| `depends` | **极简重构（空时省略）** | 字符串数组 `["ST.stm32h7", "Winbond.w25qxx", "Motorcomm.yt8512h"]`（支持可选最低版本后缀 `"ST.stm32h7 >=1.0.0"`；精确包版本锁定归 `csconfig-project.json`） |
| `sourceDir` | **合并为可选 `nativeDir`** | 默认约定：`soc`→`"native/chip"`、`driver`/`service`→模块根 `"."`（单一 3 行 `CMakeLists.txt`）、`board`→可选根 `CMakeLists.txt`（无自定义 `.c` 时零 `CMakeLists.txt`） |
| `socSourceRoot` | **直接删除** | 与 `nativeDir` 100% 重复 |
| `socIncludeRoot` | **合并为可选 `includeDir`** | 默认约定：所有类型存在 `"native/include"` 即自动生效；`nuttx_module_native.cmake` 直接消费解析后的 `includeDir` |
| `hostProject` | **替换为可选 `hostDir`** | 默认约定：存在 `"host"` 目录即纳入 Roslyn 进程内编译 |
| `deviceTreeRoot` | **可选（默认 `"devicetree"`）** | SOC 标准目录约定 |
| `deviceTreeAuthor` | **可选（默认 `"devicetree/board.cs"`）** | BOARD 标准入口约定（对齐 `v2-requirements.md` §5.1） |
| `boardConfigRoot` | **替换为可选 `configsDir`** | 默认约定 `"configs"`，扫描 `configs/*.csconfig` |
| `linkerScript` | **可选（默认 `"native/scripts/flash.ld"`）** | 仅非常规链接脚本路径时覆写 |
| `toolchainFile` | **可选（默认上游架构工具链）** | 省略时自动使用上游 `${NUTTX_DIR}/arch/${NUTTX_HARDWARE_ARCH}/src/cmake/Toolchain.cmake`（`nuttx/CMakeLists.txt:740-741`） |
| `archId` / `chipId` | **直接删除** | 单一真相源为 C# `IChip`（`hardware.cmake` 导出 `NUTTX_HARDWARE_ARCH`、`NUTTX_HARDWARE_CHIP_ID`） |
| `boardHeader` / `deviceTreeOutputs` | **直接删除** | v1 遗留死字段 |

#### 终极极简 After 示例

**1. SOC（`modules/ST/soc/stm32/h7/module.json`，4 行）**：
```json
{
  "id": "ST.stm32h7",
  "kind": "soc"
}
```

**2. DRIVER（`modules/Winbond/devices/w25qxx/module.json`、`Motorcomm/devices/yt8512h/module.json`，4 行）**：
```json
{
  "id": "Winbond.w25qxx",
  "kind": "driver"
}
```

**3. BOARD（`modules/ICS/boards/ics-stm32h723zg/module.json`，9 行）**：
```json
{
  "id": "ICS.stm32h723zg",
  "kind": "board",
  "depends": [
    "ST.stm32h7",
    "Winbond.w25qxx",
    "Motorcomm.yt8512h"
  ]
}
```

> **约定强校验**：`module_catalog.py` 解析任何 `module.json` 时立即校验其默认/覆写路径真实存在且不逃逸模块根目录（`soc` 必有 `native/chip/CMakeLists.txt`、`native/include/`、`devicetree/`、`host/`；`driver` 必有根 `CMakeLists.txt`；`board` 必有 `devicetree/board.cs`、`configs/*.csconfig`、`native/scripts/flash.ld`）。

---

### 3.3 三大模块类型目录前后对比（“一文件一职责”终极瘦身）

#### A. `SOC` 模块：`modules/ST/soc/stm32/h7/`

| Before | After | 处置与不可替代职责 |
|---|---|---|
| `CMakeLists.txt`（31 行打包）、`cmake/*.cmake.in`、`cmake/`、子目录 `.gitignore` | **删除**（`.gitignore` 合并至仓根） | 消除打包样板与重复忽略规则 |
| `module.json`（16 行 14 字段） | `module.json`（4 行 2 字段） | 唯一规范身份声明 |
| `CSConfig.cs` | `CSConfig.cs` | 芯片无提示驱动符号与芯片调优项 |
| `devicetree/**`、`host/*.cs` | `devicetree/**`、`host/*.cs` | 芯片模型与 Roslyn 节点工厂（`Stm32H7Host.csproj` 与 `module.json` 彻底解耦） |
| `native/chip/CMakeLists.txt` + `stm32h723/CMakeLists.txt` | **清理**：删除末行 `Stm32H7::Native ALIAS`、删除重复 `NUTTX_HARDWARE_CMSIS_PART_DEFINE`（已由 `nuttx_module_native.cmake` 统一注入）、收敛 `stm32h723/CMakeLists.txt` 中三重复合条件为单一权威判定 | 芯片原生 C 源码构建入口 |
| `native/include/**`、`hal/**` | `native/include/**`、`hal/**` | 芯片公开头与原厂 HAL/CMSIS 库 |

#### B. `DRIVER` 模块：`modules/Winbond/devices/w25qxx/`（`Motorcomm/devices/yt8512h/` 同构）

| Before | After | 处置与不可替代职责 |
|---|---|---|
| 根 33 行打包 `CMakeLists.txt`、`cmake/*.cmake.in`、`cmake/`、子目录 `.gitignore` | **删除** | 消除打包样板与重复 `.gitignore` |
| `host/WinbondW25qxxHost.csproj`（失效 `..\..\..\..\..\nuttx\...`） | **删除** | `BoardTreeLoader` 直接 Roslyn 编译 `host/*.cs`；同步删除 `BoardTreeLoader.cs:89-93, 377-384` 死预加载 DLL 分支，改造 `SpiW25qxxChecks.cs` / `EthFamilyChecks.cs` 经 `BoardTreeLoader` 加载 |
| `native/CMakeLists.txt`（10 行重复模板） | **删除 → 合并为根部唯一 3 行 `CMakeLists.txt`** | 由 `nuttx_module_native.cmake` 提供的 `nuttx_add_driver()` 统一包办 `CONFIG_TYPED_DRIVER_FRAMEWORK` 守卫、`STATIC` 库、`native/include`、`NuttxBuild::Config`、严格编译告警与自动推导 ALIAS |
| `module.json`（11 行 9 字段） | `module.json`（4 行 2 字段） | 唯一规范身份声明 |
| `CSConfig.cs`、`host/*.cs`、`native/{*.c, include/**}` | 原样保留 | 驱动配置、芯片无关节点、C 驱动与公开头 |

瘦身后 `modules/Winbond/devices/w25qxx/CMakeLists.txt` 全文仅 **3 行**：
```cmake
if(CONFIG_W25QXX)
  nuttx_add_driver(SOURCES native/w25qxx.c)
endif()
```

#### C. `BOARD` 模块：`modules/ICS/boards/ics-stm32h723zg/`（`ics-stm32h743xi/` 同构）

| Before | After | 处置与不可替代职责 |
|---|---|---|
| `package/`（3 文件）、`toolchains/arm-gnu.cmake` + `toolchains/`、`native/board/CMakeLists.txt` + `native/board/`、子目录 `.gitignore` | **全部删除**（不新增 `nuttx/cmake/toolchains/`） | 复用上游默认 `arch/${ARCH}/src/cmake/Toolchain.cmake`；`LD_SCRIPT` 与去掉 `-Wl,--entry=__start` 收口到 `nuttx_module_native.cmake` |
| 根 `CMakeLists.txt`（5 行空壳） | **纯声明式板包 0 `CMakeLists.txt`！** | 当板包无自定义 `.c` / 根 `CMakeLists.txt` 时，`nuttx_module_preconfig.cmake` 在 `${CMAKE_BINARY_DIR}/boards/empty-board/CMakeLists.txt` 自动生成 0 字节占位文件供上游 `NUTTX_BOARD_DIR`（`nuttx/CMakeLists.txt:391`）使用，而 `NUTTX_MODULE_BOARD_DIR` 始终指向真实板目录（提供 `native/include` 与 `flash.ld`）；未来板子若确需自定义 `.c`，只需新建一个根 `CMakeLists.txt` 即自动生效并获 `--whole-archive` 保护 |
| `configs/nsh/defconfig`（745 行文本）+ `configs/nsh/` | `configs/nsh.csconfig`（~90 行原生 JSON） | 极简板级软件策略基线 |
| `module.json`（30 行 12 字段） | `module.json`（9 行 3 字段） | 唯一规范身份与依赖声明 |
| `devicetree/board.cs`（+ 可选 `derived/*.cs`）、`native/scripts/flash.ld`、`native/include/board.h` | 保留（`board.cs` 删除冗余 `Firmware.Baseline`） | 硬件描述、链接脚本与板级公开头 |

**瘦身后一块标准纯声明式板卡只有 5 个核心文件**：`module.json`、`devicetree/board.cs`、`configs/nsh.csconfig`、`native/scripts/flash.ld`、`native/include/board.h`——**零 `CMakeLists.txt`、零 `defconfig`、零 `toolchains/`、零 `package/`！**

---

### 3.4 原生类型 JSON `.csconfig` 规范（基线 vs 产品，零 Kconfig 字符串、零 30,000 行快照）

彻底废除 Kconfig `"y"`/`"n"`/`"4096"` 字符串编码，全面使用 **JSON 原生值类型**：

| CSConfig 符号类型 | JSON 原生值示例 | 说明 |
|---|---|---|
| `bool` | `true` / `false` | 告别 `"y"` / `"n"` |
| `tristate` | `true` / `false` / `"m"` | 仅模块态用 `"m"` |
| `int` | `4096`、`0`、`-1` | 原生 JSON 数字 |
| `hex` | `"0x080e0000"` | JSON 字符串保留十六进制可读性 |
| `string` | `"nsh"`、`"nsh_main"` | 原生未加额外引号的 JSON 字符串 |

统一序列化纪律：`JavaScriptEncoder.UnsafeRelaxedJsonEscaping`（杜绝 `\u002B` 转义噪声）+ `NewLine = "\n"` + 按 key 字典序排列 + Write-If-Changed 原子落盘。

#### A. 板级默认基线：`configs/nsh.csconfig`（无 `formatVersion`、无重复 `profile`，文件名即 profile）

```json
{
  "kind": "baseline",
  "values": {
    "CONFIG_ALLOW_BSD_COMPONENTS": true,
    "CONFIG_ARCH_INTERRUPTSTACK": 4096,
    "CONFIG_ARMV7M_DCACHE": true,
    "CONFIG_ARMV7M_ICACHE": true,
    "CONFIG_ARM_MPU": true,
    "CONFIG_ARM_MPU_RESET": true,
    "CONFIG_BOARD_LATE_INITIALIZE": true,
    "CONFIG_DEBUG_ASSERTIONS": true,
    "CONFIG_DEBUG_FEATURES": true,
    "CONFIG_DEBUG_FULLOPT": true,
    "CONFIG_EXPERIMENTAL": true,
    "CONFIG_FS_FAT": true,
    "CONFIG_FS_PROCFS": true,
    "CONFIG_INIT_ENTRYNAME": "nsh",
    "CONFIG_INIT_ENTRYPOINT": "nsh_main",
    "CONFIG_INIT_STACKSIZE": 4096,
    "CONFIG_MM_DEFAULT_MANAGER": true,
    "CONFIG_NET": true,
    "CONFIG_NSH_DISABLE_MKRD": true,
    "CONFIG_NSH_LIBRARY": true,
    "CONFIG_NSH_READLINE": true,
    "CONFIG_SYSTEM_NSH": true,
    "CONFIG_TESTING_TYPED_UART": true,
    "CONFIG_TYPED_DRIVER_FRAMEWORK": true
  }
}
```

#### B. 产品用户配置：`build/product.csconfig`（无 `formatVersion`、无 `profile`、无 30,000 行 `snapshot`！）

```json
{
  "kind": "product",
  "project": {
    "kernel": { "id": "NuttX-ICS", "version": "1.0.0" },
    "apps": { "id": "NuttX-Apps", "version": "1.0.0" },
    "packages": {
      "ICS": "1.0.0",
      "Motorcomm": "1.0.0",
      "ST": "1.0.0",
      "Winbond": "1.0.0"
    },
    "board": { "id": "ICS.stm32h723zg", "profile": "nsh" }
  },
  "values": {
    "CONFIG_ARMV7M_DCACHE_WRITETHROUGH": true,
    "CONFIG_SYSTEM_DD": false
  }
}
```

#### C. 关键求解、选项组与快照分离不变量

1. **零 CLR 反射名 / 零 `\u002B` / 零 `members` 转储**：
   - 所有常规 bool 符号选项组（占 NuttX 全部选项组的 100%，如 `CONFIG_DEBUG_FULLOPT`、`CONFIG_NSH_READLINE`、`CONFIG_MM_DEFAULT_MANAGER`）直接以 `true` 写入 `"values"`，**不生成 `"choices"` 段**；
   - 仅当存在真正的多组同名消歧或无独立 bool 符号的 `IsValueChoice` 时，才输出可选极简 `"choices": { "<clean-human-key>": "<selected>" }`——严禁写入 `typeof(T).FullName!`、严禁输出 `members` 数组。
2. **全量求值快照分离至临时构建产物 `build/config-snapshot.json`**：
   - `product.csconfig` 彻底卸下 30,000 行 `"snapshot"` 包袱，变成 15~50 行的纯净用户意图文件，可直接优雅提交到客户产品 Git 仓库；
   - 完整求值结果（`effectiveValue`、`origin`、`reasons`、`emitted`）由 `export-header` / `save-user` 按需写出至 gitignored 的 `build/config-snapshot.json` 供诊断与 WPF 离线查看；
   - `Evaluation.cs` 无需内嵌快照即可自然保留被 `Origin == "rule"` 遮蔽的用户请求，而 JSON 原生 `ValueKind`（`Boolean` / `Number` / `String`）本身即提供强类型变更检测（`NEW_TYPE`）。
3. **宿主 OS 符号剥离与 `APPS_DIR` 根源剔除（Windows/Linux 100% 确定性）**：
   - `Hosts/NuttX/NuttXConfigExporter.cs` 定义 `HostOsSymbols` 排除集合（`HOST_LINUX`、`HOST_MACOS`、`HOST_WINDOWS`、`HOST_OTHER`、`TOOLCHAIN_WINDOWS`、`WINDOWS_NATIVE`、`WINDOWS_CYGWIN`、`WINDOWS_MSYS`、`WINDOWS_OTHER`、`WINDOWS_MKLINK`），并将 `EXPERIMENTAL=y` 移出 `NormalizeHostBaseline`（交由板级基线显式声明）；
   - **`APPS_DIR` 从根源剔除**：将 `"APPS_DIR"` 加入 `nuttx/tools/CSConfig/Convert/product-scope.json` 的 `"exclude_symbols": { "nuttx/Kconfig": [..., "APPS_DIR"] }` 并通过 `convert.py --sync-upstream` 重新生成 `nuttx/CSConfig.cs`（由 `csconfig-inputs.json` / `NUTTX_APPS_DIR` 唯一管理 `apps` 路径；同时验证 `sim:nsh` 遗留 `defconfig` 加载与其他被 `product-scope.json` 剔除的符号一样优雅忽略 `CONFIG_APPS_DIR`）。
4. **字符串引号归一化与三类硬件锁定全覆盖拒绝**：
   - `ApplyBaseline` / `CheckBaseline` 依据 `ConfigNode.Type` 自动将 JSON 原生值（`true`→`"y"`、`false`→`"n"`、`4096`→`"4096"`、`"nsh"`→raw `"\"nsh\""`）映射为求解器内部表示，零引号假失配；
   - 当 `HardwareFacts != null`（所有 CSConfig 板卡；`sim:nsh` 豁免）时，加载 `kind: "baseline"` 严格拒绝 `"values"` / `"choices"` 中出现：(1) `HardwareFacts.Symbols`（含芯片事实与全部无提示驱动符号）；(2) `HardwareFacts.Requirements`；(3) 任何满足 `HardwareLockedChoiceCandidate(choice) != null` 的硬件锁定选项组及成员。
5. **`save-baseline` 最小差集与回放自校验**：
   - 构造纯默认参考模型 `refModel`（同 `ConfigModule[]` + `HardwareFacts` + Host-OS 归一化，无基线、无用户编辑），剔除 `IdentitySymbol`（`BASE_DEFCONFIG`）、上述 3 类硬件锁定符号、`HostOsSymbols` 以及已与 `refModel` 等价的符号，将最小显式覆写以原生 JSON 类型写出并在内存内回放校验与当前模型 `EvaluateSettings()` 完全一致。
6. **开源架构边界守卫**：
   - `Config/` 仅处理通用原生 JSON `.csconfig` 读写与抽象排除集合；`HostOsSymbols`、上游 `nuttx/boards/` 只读 `defconfig` 加载器、`CONFIG_` 规则严格隔离在 `Hosts/NuttX/`，绝不污染 `Config/`、`Hosting/`、`Cli/`、`Wpf/`。

---

### 3.5 `csconfig-project.json`（零 `formatVersion`，与 `product.csconfig.project` 100% 同构）

```json
{
  "kernel": { "id": "NuttX-ICS", "version": "1.0.0" },
  "apps": { "id": "NuttX-Apps", "version": "1.0.0" },
  "packages": {
    "ICS": "1.0.0",
    "Motorcomm": "1.0.0",
    "ST": "1.0.0",
    "Winbond": "1.0.0"
  },
  "board": { "id": "ICS.stm32h723zg", "profile": "nsh" }
}
```

- **同构之美（100% 逐字段完全一致、零打包字符串）**：`csconfig-project.json` 与 `product.csconfig` 中的 `"project"` 字段结构 **100% 完全一致**（均不含 `definitionId`——`definitionId` 仅作为内部构建缓存脏检查指纹保存在 `build/csconfig/workspace.json` 中，修改 `board.cs` 或 `CSConfig.cs` 绝不会导致 Git 托管的 `product.csconfig` 失效或变脏），全程使用结构化 JSON 对象（`{ "id", "version" }`、`{ "id", "profile" }`），不在 JSON 字段里塞入 `@` 或 `:` 拼接字符串。
- **上游遗留 `sim:nsh` 表达**：`"packages": {}`，`"board": { "id": "NuttX-ICS.sim", "profile": "nsh" }`（CLI 保持 `--board sim --config nsh` 简写）。
- 可选 `"features": ["Utilities.trace"]` 为空时省略。

---

## 4. 依赖解析、跨机器确定性与零泄漏 CMake 集成

### 4.1 规范身份语法与板身份正交契约

#### 4.1.1 规范模块 `id`（已锁定方案 1A）

采用点命名空间 `<PackageId>.<lowercase-slug>`（板模块去重厂商前缀）：`ST.stm32h7`、`Winbond.w25qxx`、`Motorcomm.yt8512h`、`ICS.stm32h723zg`、`ICS.stm32h743xi`。首个 `.` 替换为 `::` 即可无损推导 CMake 目标名（`Winbond::w25qxx`），且与文件系统 `/`、NuttX `BASE_DEFCONFIG` 零冲突。

#### 4.1.2 板身份双概念正交契约（零冲突全链路映射）

| 消费方 / 位置 | 使用的值 | 实测示例（H723） | 说明 |
|---|---|---|---|
| `module.json` `id`、`csconfig-project.json` `board.id`、`csconfig-inputs.json` `board.id` | 规范模块 ID（`<Pkg>.<Slug>`） | `"ICS.stm32h723zg"`（配合 `"profile": "nsh"`） | 全局唯一、归属 `ICS` 包、跨机器锁定 |
| `BoardDefinition.Name`（`board.cs`）、`HardwareProfile.BoardId` | 硬件板名 | `"ics-stm32h723zg"` | 物理硬件 SKU 标识，随 DTB 下发 |
| `board.dtb` `/board`、`dtb/<board>.dtb`、`HardwareViewSummary.MainBoardName` | `BoardDefinition.Name` | `"ics-stm32h723zg"` | 保持 `test_selected_board.py:293`、`BoardProfileChecks.cs:64` 零破坏 |
| `hardware.cmake` `NUTTX_HARDWARE_BOARD`、`NUTTX_BOARD` | `BoardDefinition.Name` | `"ics-stm32h723zg"` | 与 `BoardProfiles.cs:2567`、`nuttx/CMakeLists.txt:210-211` 一致 |
| `CONFIG_BASE_DEFCONFIG`、`ProfileIdentity` | `${BoardDefinition.Name}/${profile}` | `"ics-stm32h723zg/nsh"` | 与 `nuttx/CMakeLists.txt:561-566` 严格一致 |
| `UserProfileName`（`BoardProfiles.cs:2567, 2594`） | `${BoardDefinition.Name}:${profile}` | `"ics-stm32h723zg:nsh"` | `boardConfig.StartsWith(profile.BoardId + ":")` 恒真 |
| `project.py init --board` / Monorepo `-DBOARD=` | 规范 ID 或无歧义简写 | `ICS.stm32h723zg`、`stm32h723zg`、`ics-stm32h723zg`、`sim` | 精确匹配 `module.id` 优先，其次唯一匹配短后缀或 `BoardDefinition.Name`，歧义即报错 |
| 侧边栏逻辑源路径（`ConfigWorkspace.cs:126,150,454`） | `modules/<module.id>/<rel>` | `modules/ST.stm32h7/source-check/CSConfig.cs` | 路径深度减少 1 级，`ConvertedConfig.cs:390-393` 天然兼容，同步更新 `test_selected_board.py:107` |

### 4.2 跨机器确定性的数学证明

设开发机 A 与 CI 机 B 将同一组源码包检出到任意目录名/盘符/操作系统，各自通过 `project.py register <dir>` 写入本机 SQLite 映射 $R_A, R_B$：

1. **路径隔离不变量**：所有 Git 托管文件均不含任何本地路径或目录名。
2. **发布者所有权单射定理**：`register` 与 `resolve` 强检每包盘上 `csconfig-package.json` 仍声明完全一致的 `(pkg_id, pkg_ver, kind)`，且包内每个 `module.json` 满足 `prefix(module.id) == pkg_id` 且互异；结合 `csconfig-project.json` 中 `"packages"` 对象键唯一（每包至多 1 个版本），全局映射 $M: \text{module.id} \to \text{Module}$ 必为**严格单射**。第三方包 `Acme@1.0.0` 仅能发布 `Acme.*`，绝不可能与 `ST.stm32h7` 碰撞。
3. **拓扑闭包同构定理**：依赖图仅由 `module.json` 的规范 `id` 构成，从固定入口 `board` 与 `features` 按确定序遍历 DAG，在 $R_A$ 与 $R_B$ 上产出完全相同的模块闭包序列。
4. **指纹路径无关定理**：侧边栏逻辑路径使用规范 `modules/<module.id>/<rel>`，因此内部构建缓存 `build/csconfig/workspace.json` 中的 `definitionId` 跨机器逐字节一致，且不侵入用户侧 `product.csconfig`。

### 4.3 Per-User SQLite 注册表与零 NuGet 恢复路径

- **单一 `packages` 表（无冗余副表）**：
  ```sql
  CREATE TABLE IF NOT EXISTS packages (
      id      TEXT NOT NULL,
      version TEXT NOT NULL,
      kind    TEXT NOT NULL CHECK (kind IN ('kernel', 'apps', 'modules')),
      path    TEXT NOT NULL UNIQUE,
      display TEXT NOT NULL,
      PRIMARY KEY (id, version)
  );
  ```
  `resolve` 与 `list --modules` 运行期直读盘上 `csconfig-package.json` + `module.json`（<5 ms），零陈旧风险、单一真相源。CLI 命令：`register`、`relocate`、`unregister <id>@<version>`、`list [kernel|apps|modules] [--modules]`、`init`、`resolve`。
- **WPF 离线便携恢复（零 NuGet、1 次 Python 进程）**：`PortableWorkspace.cs` 将 `product.csconfig` 的 `project` 写入临时 `csconfig-project.json`，单次调用 `project.py resolve` 得到 `csconfig-inputs.json`，再在当前 C# 进程内直接执行 `ConfigWorkspace.ConfigureFromInputs(...)`——删除 `cmake`、第二 `CSConfig.Cli.exe` 及嵌入资源 `Project.cmake.in`（`CSConfig.NuttX.csproj:17`），零新增 SQLite NuGet。

### 4.4 统一构建管线与零泄漏 CMake 集成

```mermaid
flowchart TB
    subgraph Sources["发布者源码仓 (任意本地路径)"]
        PKG["csconfig-package.json (纯目录索引)"]
        MOD["module.json (4-9 行自包含)"]
        DT["devicetree/board.cs + derived/*.cs"]
        BASE["configs/nsh.csconfig (原生 JSON baseline)"]
    end

    subgraph Entry["唯一解析入口 (便携工程与 Monorepo 合一)"]
        M1["便携工程: 5 行 CMakeLists.txt + csconfig-project.json"]
        M2["Monorepo 根工程: cmake -DBOARD=ics-stm32h723zg"]
        RES["project.py resolve (单进程 + SQLite)"]
    end

    subgraph Build["build/ 统一构建目录"]
        IN["csconfig-inputs.json (唯一解析输入契约)"]
        CS["CSConfig 单进程 Host (Config + Hardware + Codegen)"]
        PROD["product.csconfig (极简用户覆盖)"]
        SNAP["config-snapshot.json (临时全量诊断快照)"]
        ART["generated/typed/* + hardware.cmake + config.h + .config"]
        FW["ExternalProject -> nuttx/CMakeLists.txt (直读 csconfig-inputs.json)"]
    end

    PKG --> RES
    MOD --> RES
    M1 --> RES
    M2 --> RES
    RES --> IN
    IN --> CS
    DT --> CS
    BASE --> CS
    PROD -.-> CS
    CS -->|"Write-If-Changed"| ART
    CS -.->|"按需导出"| SNAP
    IN -->|"string(JSON) 直读"| FW
    ART --> FW
```

#### CMake 集成五大硬要求

1. **客户便携工程 `Project.cmake.in` 零 SQLite 泄漏（~5 行极简模板）**：
   - 删除原 `Project.cmake.in` 中 24 行内联 Python `sqlite3` 查表脚本（绝不把内部 SQLite 路径、表名、列名泄漏进客户 Git 仓库！）；
   - `project.py register` 注册 `kernel` 时，在注册表根目录同步维护极薄引导文件 `csconfig-bootstrap.cmake`（或通过 CMake 用户包注册表导出 `CSConfig` 引导包），客户项目 `CMakeLists.txt` 缩减为干净的 ~5 行：
     ```cmake
     cmake_minimum_required(VERSION 3.20)
     project(MyProduct LANGUAGES NONE)
     find_package(CSConfig CONFIG REQUIRED)
     csconfig_project()
     ```
   - `csconfig_project()` 内部自动调用单次 `project.py resolve` 生成 `build/csconfig-inputs.json`，加载 `workspace.cmake`（提供 `menuconfig`/`dtb`/`config-header`），并按需挂接 `nuttx_add_firmware()` 直接编译固件。
2. **轻量 `nuttx/cmake/nuttx_module_sdk.cmake`（取代 `tools/ModuleSdk/` 7 文件与 15 个模块样板）**：
   - 外层顶层工程保持 `project(... LANGUAGES NONE)`，确保配置工作区或运行 `menuconfig`/`dtb`/`config-header` 时**不依赖交叉编译器**；
   - `nuttx_add_firmware(NAME ... INPUTS ... CSCONFIG_DIR ... GENERATED_DIR ... [SOURCES ...] [SYNC_ARGS ...])` 完整保留 `SOURCES`（`NUTTX_SELECTED_SOURCES`）、`${F_NAME}-sync` 与 `ExternalProject_Add`（仅固件构建目标触发交叉编译，传入 `-DNUTTX_WORKSPACE_INPUTS` 与 `-DNUTTX_CSCONFIG_DIR`）。
3. **`nuttx_add_driver()` 与 `nuttx_module_native.cmake` 安全不变量**：
   - `nuttx_module_native.cmake` 提供 `nuttx_add_driver(SOURCES ...)` 辅助函数，自动执行 `CONFIG_TYPED_DRIVER_FRAMEWORK` 守卫、创建静态库、添加 `native/include`、链接 `NuttxBuild::Config`、配置 `-ffunction-sections -fdata-sections -Wall -Wextra -Werror` 并注册自动推导的 ALIAS `<Vendor>::<Name>`；使每个片外驱动包缩减为唯一 3 行根 `CMakeLists.txt`；
   - `soc` 直接映射至 `arch`，`board` 直接映射至 `board`；**`arch`、`board` 与所有启用的 `driver`/`service` 目标全部保留在 `_selected_native_targets` 中**，确保 `nuttx_module_verify_sources.cmake` 的 `SELECTED vs CORE` 与 `SELECTED vs SELECTED` 重复编译单元校验 100% 有效；
   - **完整保留**自定义板 `.c` 的 `-Wl,--whole-archive` 保护、`NUTTX_HARDWARE_CMSIS_PART_DEFINE` 统一传播、Gate-4 公开头文件隔离（直读解析后的 `includeDir`）、以及板级 `LD_SCRIPT` 设置与 `-Wl,--entry=__start` 清理；
   - **纯声明式板包零 `CMakeLists.txt`**：当板目录不存在根 `CMakeLists.txt` 时，`nuttx_module_preconfig.cmake` 自动在 `${CMAKE_BINARY_DIR}/boards/empty-board/CMakeLists.txt` 写出 0 字节占位文件并令 `NUTTX_BOARD_DIR` 指向该目录（满足上游 `nuttx/CMakeLists.txt:391`），同时 `NUTTX_MODULE_BOARD_DIR` 始终指向真实板目录供 `native/include`、`flash.ld` 与头文件符号链接使用。
4. **`selected-board.cmake` 完备配置依赖追踪**：
   - 直接遍历 `csconfig-inputs.json` 中所有模块（含 `board`/`soc`/`driver`/`service`）的 `manifest`、`hostDir`、`deviceTreeRoot`、`deviceTreeAuthor` 及 `board.baseline`（`configs/nsh.csconfig`）加入 `CMAKE_CONFIGURE_DEPENDS`。
5. **上游 `nuttx/CMakeLists.txt` 零缩进守卫与关联接缝**：
   - 行 93：`if(NUTTX_WORKSPACE_INPUTS) include(nuttx_module_preconfig) endif()`；
   - 行 141：前置 `if(NUTTX_WORKSPACE_INPUTS)` 空分支 + 原行改为 `elseif(...)`，**上游行 141–203 零缩进变动**；
   - 行 219：`if(NOT NUTTX_CSCONFIG_DIR AND NOT EXISTS "${NUTTX_DEFCONFIG}")`；
   - 删除死自定义代码块（行 `516–549, 574, 621–629, 655–662`），对上游内核**净减行**；
   - 行 733–742：`if(NUTTX_WORKSPACE_INPUTS AND NUTTX_MODULE_TOOLCHAIN_FILE)` 仅显式覆写时接管，否则走上游默认 `arch/${CONFIG_ARCH}/src/cmake/Toolchain.cmake`；
   - 同步更新 `nuttx/cmake/nuttx_generate_headers.cmake`（行 `49, 58, 70, 92` 切至 `NUTTX_WORKSPACE_INPUTS` 与 `NUTTX_MODULE_BOARD_INCLUDE_ROOT` / `NUTTX_MODULE_SOC_INCLUDE_ROOT`），删除 `nuttx/cmake/nuttx_kconfig.cmake`（行 `203, 258`）死 `NUTTX_MODULE_KCONFIG_ROOT` 分支。

---

## 5. 受影响文件清单、测试矩阵与分批实施计划

### 5.1 跨 6 个仓库 + 顶层工作区精确影响清单

| 仓库 | Delete-First 直接删除 | 修改 | 新增 |
|---|---|---|---|
| **工作区根** | 5x `find_package` 与 `ics-stm32h723zg` 硬编码分支 | `CMakeLists.txt`（通用极简入口） | — |
| **`nuttx/`** | `tools/ModuleSdk/` 全目录（7 文件）；`ensure-host.cmake` 中 `csconfig_ensure_in_tree_packages`；`ConfigWorkspace.cs` 双轨；`NuttXSidecarProvider.cs` `CollectDefconfigChain`；`BoardTreeLoader.cs:89-93, 377-384` 死预加载 DLL 分支；`UserConfig.cs` v4 与内嵌 30,000 行快照逻辑；`BoardContracts.cs` `FirmwareDecl.Baseline`；`CSConfig.NuttX.csproj:17` 嵌入 `Project.cmake.in`；`nuttx/cmake/nuttx_kconfig.cmake:203, 258` 死分支 | `csconfig-package.json`；`CMakeLists.txt`（零缩进守卫 + 净减行）；`cmake/nuttx_module_preconfig.cmake`、`cmake/nuttx_module_native.cmake`（新增 `nuttx_add_driver()` + 占位板 CMake + 收口 `LD_SCRIPT`）、`cmake/nuttx_generate_headers.cmake`、`cmake/nuttx_kconfig.cmake`；`tools/CSConfig/ProjectInit/`（`registry.py`、`module_catalog.py`、`project.py`、`Project.cmake.in` 缩至 ~5 行、`README.md`）；`tools/CSConfig/workspace.cmake`、`selected-board.cmake`、`ensure-host.cmake`；`tools/CSConfig/Hosting/HostContracts.cs`；`tools/CSConfig/Config/`（`UserConfig.cs`、`ProjectIdentity.cs`、`GenericHeaderExporter.cs`、`ConvertedConfig.cs`、`Evaluation.cs`）；`tools/CSConfig/Convert/product-scope.json`（`nuttx/Kconfig` 排除 `APPS_DIR`）及由 `convert.py --sync-upstream` 重新生成的 `nuttx/CSConfig.cs`；`tools/CSConfig/Hosts/NuttX/`（`CSConfig.NuttX.csproj`、`ConfigWorkspace.cs`、`PortableWorkspace.cs`、`BoardProfiles.cs`（行 2108）、`BoardTreeLoader.cs`、`NuttXConfigExporter.cs`、`NuttXHostAdapter.cs`、`NuttXSidecarProvider.cs`）；`tools/CSConfig/Cli/Program.cs`；`tools/CSConfig/Wpf/` | `cmake/nuttx_module_sdk.cmake`（约 120 行） |
| **`apps/`** | — | `csconfig-package.json`（删除 `formatVersion`） | — |
| **`modules/ST/`** | `soc/stm32/h7/CMakeLists.txt`、`soc/stm32/h7/cmake/`（2 文件）、子目录 `.gitignore`、`native/chip/CMakeLists.txt` 末行 ALIAS 与重复 `NUTTX_HARDWARE_CMSIS_PART_DEFINE` | `csconfig-package.json`（纯目录数组）；`soc/stm32/h7/module.json`（4 行）；`native/chip/stm32h723/CMakeLists.txt`（统一单条件） | — |
| **`modules/ICS/`** | 两个板的 `configs/nsh/defconfig`、`package/`（6 文件）、`toolchains/`（2 文件）、`native/board/`（2 文件）、根 `CMakeLists.txt`（2 文件）、子目录 `.gitignore`；`ics-stm32h723zg/devicetree/board.cs` 中 `Firmware.Baseline` | `csconfig-package.json`（纯目录数组，删 `requires`）；两个板的 `module.json`（9 行） | `boards/ics-stm32h723zg/configs/nsh.csconfig`、`boards/ics-stm32h743xi/configs/nsh.csconfig`（原生 JSON `baseline`） |
| **`modules/Winbond/`** | `devices/w25qxx/cmake/`（2 文件）、`devices/w25qxx/host/WinbondW25qxxHost.csproj`、`devices/w25qxx/native/CMakeLists.txt`、子目录 `.gitignore` | `csconfig-package.json`；`devices/w25qxx/module.json`（4 行）；根 `devices/w25qxx/CMakeLists.txt`（缩减为 3 行 `nuttx_add_driver()`） | — |
| **`modules/Motorcomm/`** | `devices/yt8512h/cmake/`（2 文件）、`devices/yt8512h/host/MotorcommYt8512hHost.csproj`、`devices/yt8512h/native/CMakeLists.txt`、子目录 `.gitignore` | `csconfig-package.json`；`devices/yt8512h/module.json`（4 行）；根 `devices/yt8512h/CMakeLists.txt`（缩减为 3 行 `nuttx_add_driver()`） | — |

**总净瘦身**：直接删除 **36+ 个冗余文件**（15 个 CMake 打包样板 + 7 个 `ModuleSdk` 脚手架 + 2 个 `toolchains/arm-gnu.cmake` + 2 个板根空壳 `CMakeLists.txt` + 2 个 `native/board/CMakeLists.txt` + 2 个驱动 `native/CMakeLists.txt` + 2 个失效 `.csproj` + 2 个 745 行 `defconfig` + 重复子目录 `.gitignore`），消除 **10 次 configure 冗余子进程**，彻底清零客户工程中的内联 SQLite 泄漏。

### 5.2 自动化测试改造清单（全量覆盖）

| 测试类别 | 精确文件清单 | 改造内容 |
|---|---|---|
| Python 集成/注册表测试 | `test_project_init.py`、`test_module_catalog.py`、`test_selected_board.py`、`test_workspace.py` | 适配无 `formatVersion` 包/模块/项目清单、模块目录索引、继承包版本、结构化 `{ "id", "version" }` / `{ "id": "NuttX-ICS.sim", "profile": "nsh" }`、原生 JSON `.csconfig`、`modules/<Id>/...` 路径（`test_selected_board.py:107`）；新增命名空间防抢注、`unregister`、跨目录改名确定性、5 行 `Project.cmake.in` 便携工程直接编译测试 |
| 架构边界守卫 | `check_architecture_boundaries.py` | Batch 1 / 1B / 2 强制门禁，保证 `Config/`、`Hosting/`、`Cli/`、`Wpf/` 零 NuttX 泄漏 |
| 核心配置与硬件测试 | `UserConfigChecks.cs`、`BoardProfileChecks.cs`、`HardwareContractsChecks.cs`、`BootArtifactsChecks.cs`、`CodegenChecks.cs`、`DriverInclusionChecks.cs`、`TypedFirmwareCompileChecks.cs` | 适配原生 JSON 类型、`ValueKind` 类型检测、无内嵌快照（`build/config-snapshot.json`）、零 `\u002B` / 零 CLR 反射名、Host-OS 剥离与 `product-scope.json` 根源剔除 `APPS_DIR`（验证 `sim:nsh` 遗留 `defconfig` 优雅忽略）、三类硬件锁定拒绝、`save-baseline` 回放自校验 |
| 外设族与 H723 测试（12 个） | `AdcFamilyChecks.cs`、`BdmaMemoryChecks.cs`、`CanFamilyChecks.cs`、`EthFamilyChecks.cs`、`GpioFamilyChecks.cs`、`H723FmcSdramChecks.cs`、`H723MultiGraphChecks.cs`、`H723UsbChecks.cs`、`I2cFamilyChecks.cs`、`OspiFlashChecks.cs`、`PwmFamilyChecks.cs`、`SpiW25qxxChecks.cs` | 切换 `configs/nsh.csconfig`；`SpiW25qxxChecks.cs` 与 `EthFamilyChecks.cs` 移除已删除驱动 `.csproj` 的 `#:project` 引用，改为经 `BoardTreeLoader` 加载 |
| WPF 测试 | `NuttXWpfChecks/WorkspaceChecks.cs`、`Wpf/Tests/HostChecks.cs`、`Wpf/Tests/FileDialogChecks.cs` | 适配原生 JSON `.csconfig`、`build/config-snapshot.json` 离线查看与零 CMake 直连恢复路径 |

### 5.3 分批实施计划与验证门禁

1. **Batch 1 — `.csconfig` 基线落地与消灭自研板 `defconfig`**
   - 实现 `.csconfig` `baseline`/`product` 加载与 `save-baseline`，生成 `ics-stm32h723zg/configs/nsh.csconfig`（与原 `defconfig` 导出的 `config.h`/`.config` 逐字节一致后删除 `defconfig`），机械转换 `ics-stm32h743xi/configs/nsh.csconfig` 脚手架并删除 `defconfig`（待 H743 正式 `BoardDefinition` 落地后补做逐字节对比）；清理 `CollectDefconfigChain` 与 `Firmware.Baseline`。
   - **门禁**：`check_architecture_boundaries.py` + `UserConfigChecks` + `BoardProfileChecks`（含 `sim:nsh`）+ H723 `config.h` 逐字节对比。
2. **Batch 1B — `.csconfig` Ruthless Purity 终极纯化**
   - 切换为原生 JSON 值类型（`true`/`false`/`int`/`hex`/`string`）、消除 CLR 反射名 / `\u002B` / `members`、普通 bool 选项组直入 `"values"`、将 `"APPS_DIR"` 加入 `nuttx/tools/CSConfig/Convert/product-scope.json` 的 `exclude_symbols["nuttx/Kconfig"]` 并运行 `convert.py --sync-upstream` 重生成 `nuttx/CSConfig.cs`（验证 `sim:nsh` 遗留 `defconfig` 优雅忽略）、删除 `formatVersion` / `profile` / 30,000 行内嵌 `snapshot`（迁至 `build/config-snapshot.json`）以及 `product.csconfig` 中的 `definitionId`（仅保留在内部 `build/csconfig/workspace.json` 作为构建缓存脏检查指纹），使 `product.csconfig.project` 与 `csconfig-project.json` 100% 逐字段一致；`Evaluation.cs` 原生保留被 `Origin == "rule"` 遮蔽的请求并用 JSON `ValueKind` 做类型变更检测。
   - **门禁**：`check_architecture_boundaries.py` + 全量 C# 测试（含 `UserConfigChecks`、`BoardProfileChecks`、`NuttXWpfChecks`、`Wpf/Tests`）+ 重新生成 `configs/nsh.csconfig` 并复核 `config.h` 逐字节一致。
3. **Batch 2 — 包/模块 Schema 终极极简化、注册表升级与 `.csproj` 清理**
   - 升级 `registry.py`、`module_catalog.py`、`project.py`（单表 `packages`、`unregister`、发布者命名空间强校验、模块目录路径自动补 `/module.json`、继承包 `version`、无 `formatVersion`）；
   - 迁移 6 仓 `csconfig-package.json` 与 5 份 `module.json`（SOC/DRIVER 4 行，BOARD 9 行）；删除 `WinbondW25qxxHost.csproj`、`MotorcommYt8512hHost.csproj` 与 `BoardTreeLoader.cs` 死预加载 DLL 分支；升级 `ProjectIdentity.cs`、`ConfigWorkspace.cs`、`PortableWorkspace.cs`、`SpiW25qxxChecks.cs`、`EthFamilyChecks.cs`。
   - **门禁**：`check_architecture_boundaries.py` + `test_project_init.py` + `test_module_catalog.py` + 全部 C# Host 测试。
4. **Batch 3 — CMake 零泄漏统一集成与 Delete-First 大扫除**
   - 新增 `nuttx/cmake/nuttx_module_sdk.cmake` 与注册表引导 `csconfig-bootstrap.cmake`（`Project.cmake.in` 缩至 ~5 行）；改造 `nuttx_module_preconfig.cmake`（占位空板 CMake）、`nuttx_module_native.cmake`（`nuttx_add_driver()` + 保留 `arch`/`board` 所有权校验、`--whole-archive`、`CMSIS` 宏与 Gate-4 隔离）、`nuttx_generate_headers.cmake`、`nuttx_kconfig.cmake`、`nuttx/CMakeLists.txt`（零缩进守卫）、`workspace.cmake`、`selected-board.cmake` 与根 `CMakeLists.txt`；
   - 删除 `nuttx/tools/ModuleSdk/` 7 文件、15 个打包样板、2 个 `toolchains/arm-gnu.cmake`、2 个板根空壳 `CMakeLists.txt`、2 个 `native/board/`、2 个驱动 `native/CMakeLists.txt`（切换为 3 行根 `CMakeLists.txt`）、子目录重复 `.gitignore` 与 `ST/native/chip` 冗余代码。
   - **门禁**：`test_selected_board.py` + `test_workspace.py` + Monorepo 根工程全量编译 `ics-stm32h723zg` ELF/HEX + 独立临时目录 5 行便携工程 `init → cmake -S -B → cmake --build` 端到端全绿。
5. **Batch 4 — 文档与规范收口**
   - 更新 `ProjectInit/README.md`、`v2-requirements.md`（§5.1 / §5.7 / §5.8）与模块 `README.md`。

---

### 5.4 已拍板设计决策（LOCKED）

以下 3 项核心决策及 Ruthless Purity 升级已由用户正式拍板锁定，各实施批次严格遵照执行：

1. **决策 1（LOCKED — 方案 1A）**：规范模块 `id` 采用点命名空间 `<PackageId>.<lowercase-slug>` 且板模块去重厂商前缀（`ST.stm32h7`、`Winbond.w25qxx`、`Motorcomm.yt8512h`、`ICS.stm32h723zg`、`ICS.stm32h743xi`）；`BoardDefinition.Name` / DTB `board` / `CONFIG_BASE_DEFCONFIG` 保持 `"ics-stm32h723zg"`（见 §4.1.2 映射表）。
2. **决策 2（LOCKED — 方案 2A）**：板级默认基线采用扁平路径 `configs/<profile>.csconfig`（如 `configs/nsh.csconfig`），文件名即 profile，零冗余子目录。
3. **决策 3（LOCKED — 方案 3A）**：`module.json` 中 `depends` 采用极简字符串数组（`["ST.stm32h7", "Winbond.w25qxx", "Motorcomm.yt8512h"]`，支持可选 `"<id> >=<ver>"` 后缀）。
4. **Ruthless Purity 锁定升级（LOCKED — 全部 6 项）**：
   - `.csconfig` 全面使用原生 JSON 值类型（`true`/`false`/`int`/`hex`/`string`），零 `"y"`/`"n"`/`"4096"`；
   - 常规 bool 选项组直入 `"values"`，零 CLR 反射名、零 `\u002B`、零 `members` 转储；
   - `"APPS_DIR"` 加入 `nuttx/tools/CSConfig/Convert/product-scope.json` 的 `exclude_symbols["nuttx/Kconfig"]` 并经 `convert.py --sync-upstream` 同步重生成 `nuttx/CSConfig.cs`，从根源消除板级基线与配置符号图中的工作区路径；
   - 全线清单与配置删除无意义的 `formatVersion`、重复 `profile`、重复模块 `version`、`product.csconfig` 内嵌的 30,000 行 `snapshot`（分离至临时 `build/config-snapshot.json`）以及用户侧 `definitionId`（仅保留在内部 `build/csconfig/workspace.json` 做构建缓存脏检查），`csconfig-project.json` 与 `product.csconfig.project` 100% 逐字段一致；
   - 驱动包收敛为唯一 3 行根 `CMakeLists.txt`（`nuttx_add_driver()`），纯声明式板包 0 `CMakeLists.txt`（构建期合成 0 字节占位），`ST/native/chip` 清理重复宏与三重复合条件，合并子目录 `.gitignore`；
   - 便携工程 `Project.cmake.in` 缩至 ~5 行零 SQLite 泄漏引导。
