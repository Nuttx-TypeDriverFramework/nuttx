# NuttX C# NativeAOT 应用工程与双阶段 SDK 架构设计

> 本文是 [SDK 与模块工作流设计](sdk-package-workflow.md)（D32）的专项配套架构蓝图，定义如何将原有的 `ics_out_of_tree_in_reg_mode`（Stage-1 底座生产者）与 `ICS_CSharpBoardSdk`（Stage-2 C# 应用消费者）彻底收编进统一的强类型资源树 + SDK 管理器 + VS 2026 生态中，实现 **「固件底座自动产出板级 Runtime 包 → SDK 管理器统一注册/分发 → VS 2026 极简纯 C# 应用工程一键编译」** 端到端闭环。

---

## 1. 宏观架构总览（Stage-1 与 Stage-2 正交解耦）

整个生态严格划分为**两类完全独立、面向不同人群的工程**，两者仅通过标准化的**「板级运行时包（Board Runtime Package）」**契约衔接：

```mermaid
flowchart LR
  subgraph S1["Stage-1：NuttX 固件工程（C / BSP / 底座开发者）"]
    B1["board.cs<br/>new NuttXKernel / new NativeAotRuntime<br/>new DotNetTypedSdk / new Lvgl"]
    B2["CSConfig + CMake + Ninja + GCC"]
    B1 --> B2
  end

  subgraph PKG["标准交付契约：板级运行时包 (kind: dotnet-runtime)"]
    P1["runtime-board.json（架构/FPU/宏/能力声明）"]
    P2["nativeaot-layout.json（RAM / XIP 布局）"]
    P3["linker/nuttx_symbols.ld（底座导出符号表）"]
    P4["libs/*.a（PAL 静态库 + 可选模块库）"]
    P5["include/（极简胶水头）+ runtime/*_enc.bin（仅加密底座）"]
  end

  subgraph REG["NuttX SDK 管理器（nuttx-sdk）"]
    R1["C# AOT SDK 独立标签页<br/>Nuttx.NativeAot.Sdk（单一版本号：toolchain + build + tools + runtimes/*）"]
    R2["本地安装目录<br/>%LOCALAPPDATA%\NuttxSdk\nativeaot-sdks\&lt;version&gt;\"]
    R3["纯 C# 开源库（NuGet Feed）<br/>NuttX.Typed / NuttX.Lvgl / Simulator"]
  end

  subgraph S2["Stage-2：NuttX C# 应用工程（纯 C# 上层开发者）"]
    A1["极简 .csproj<br/>&lt;NuttxSdkVersion&gt; + &lt;NuttxBoard&gt; + &lt;Import Nuttx.NativeAot.targets&gt;"]
    A2["dotnet publish -r linux-arm<br/>ILC (.o) → Linker (对齐符号表) → App ELF / Pack"]
    A1 --> A2
  end

  B2 -->|"自动导出 build/runtime-package/&lt;board&gt;/"| PKG
  PKG -->|"publish-board-runtime.ps1 汇入统一 SDK 仓"| REG
  REG -->|"catalog.json nativeaotSdks 一键安装 + MSBuild Import"| S2
```

### 核心设计原则（零妥协）
1. **彻底分家，互不污染**：固件工程与 C# 应用工程是两种不同工程类型；纯 C# 客户永远不碰 CMake、CSConfig、DTB、内核源码或 C 头文件。
2. **三类仓库严格分权（开源 / 客户二进制 / 内部闭源源码）**：
   - **开源生态仓**（`nuttx`、`apps`、`modules/DotNet`、`modules/ICS`、`modules/LVGL`、`nuttx-sdk-tools`）：只包含开源驱动、公开 C# API 封装（`NuttX.Typed` / `NuttX.Lvgl`）以及公开包协议（`dotnet-aot-sdk` / `dotnet-runtime` / `runtime-board.json`），**严禁写入任何 AOT 编译器或运行时源码/二进制**。
   - **客户二进制分发仓**（`nuttx-nativeaot-sdk`，单一扁平化统一 SDK 仓，经 `catalog.json` 顶层 `nativeaotSdks` 数组由 SDK 管理器「C# AOT SDK」标签页一键拉取）：根目录包含 `sdk.json`、`build/`、`tools/`、`toolchain/`（已剥离全部 `.pdb`）与 `runtimes/<board>/`（如 `stm32h723`、`stm32h743-aot-base` 等预编译板级运行时），**单一版本号、零 AOT 源码、零 NuGet 壳包与 NTFS Junction 复杂度**。
   - **内部闭源源码仓**（仅内部持有，绝不对外开放）：`runtime_nuttx_objectflow_v2`（编译器与运行时源码）与私有收编的 `nativeaot-runtime` C++ Loader/Runtime 源码（用于内部编出底座固件与导出客户二进制板包）。
3. **单一扁平 SDK（一版本 + 一工具链 + 全板级运行时）**：全生态只维护**唯一一份**扁平化 `Nuttx.NativeAot.Sdk` 仓库（`sdk.json` 声明统一版本号）；MSBuild targets 通过相对路径自动定位同目录下的 `toolchain/`、`tools/`、`build/` 与 `runtimes/$(NuttxBoard)/`，芯片架构参数（`-march` / `-mfpu` / 宏）全部下沉到各板包自身的 `runtime-board.json`，新增 723 / 743 / 753 / 第三方板子时工具链零改动。
4. **Delete First（清理历史包袱）**：坚决删除旧手写 P/Invoke（`Ics.Rtos.Common`）、旧环境变量配置器（`IcsSdkConfig.exe`）、旧 LVGL 绑定脚本（`tools/bindings/`）、旧 NuGet 缓存补丁（`publish_sample.py`）、旧注册表脚本（`init_user_project.py`）、`Mono/` 及源码树写入污染。
5. **源码树绝对只读**：Thunk 跳板汇编（`ics_loader_symbol_thunks.s`）、`AsmOffsets.inc`、板级运行时包全部输出到工程 `build/` 目录，严禁写回源码目录。

---

## 2. 现有资产「留 / 拆 / 删」决策清单

### 2.1 `ICS_CSharpBoardSdk\ICS` 瘦身与拆分

| 原路径 | 处置 | 说明 |
|---|---|---|
| `build/msbuild/Ics.NativeAot.Nuttx.targets` | **保留 → 迁入 `nuttx-nativeaot-sdk/build/msbuild/Nuttx.NativeAot.targets`** | 核心 MSBuild 编排入口；通过 `$(MSBuildThisFileDirectory)..\..` 自动解析 `NuttxNativeAotSdkRoot`，直接定位同仓 `toolchain/`、`tools/`、`build/` 与 `runtimes/$(NuttxBoard)/`。 |
| `build/nativeaot/{templates,src}/` | **保留并去硬编码 → `nuttx-nativeaot-sdk/build/nativeaot/`** | 移除 `templates/CMakeLists.txt` 中写死的 `-march=armv7e-m` / `-mfpu=fpv5-d16` / `STM32H723xx`，改为读取板包 `runtime-board.json`。 |
| `toolchains/dotnet-nativeaot/` | **保留（剥离 `.pdb`）→ 迁入 `nuttx-nativeaot-sdk/toolchain/`** | `ilc.exe`、`ilc-protect-assembly.exe` 与 ARM NativeAOT Runtime/BCL 库；发布时剥离全部 `.pdb` 后直接随统一 SDK 仓分发，彻底消除独立工具链包与 NTFS Junction。 |
| `tools/nativeaot-link/` | **保留 6 个核心脚本，删 1 个** | 保留 `gen_nativeaot_link_script.py`、`post_link_crc.py`、`gen_frozencore_exports_ld.py`、`prune_frozencore_contract.py`、`managed_debug_link.py`、`firmware_package.py`；**删除**已废弃的 `gen_frozencore_gc_roots.py`。 |
| `tools/binmake/` | **保留** | PackV13 固件签名/打包（`IcsNativeAotEnableBinMake` 开关可控）。 |
| `tools/boot-manifest/` | **保留** | 生成 28 字节 `"BMAN"` 启动头供 Bootloader 启动 `Full` 或 `FrozenCore + UserApp`；`firmware_package.py` 打整机部署包强依赖它，普通 `dotnet publish` 无配置时自动跳过。 |
| `tools/debug/` | **拆为独立可选调试包** | `Ics.IgdbXrpc.GdbServer.exe` + `managed_debug.py`，编译零依赖，供真机托管调试使用。 |
| `platforms/boards/stm32h723_public/` | **迁入 `nuttx-nativeaot-sdk/runtimes/stm32h723/`** | 规范为标准板级运行时目录（含 `runtime-board.json`，见第 3 节契约），后续 `stm32h743-aot-base` / `753` 等同构并列存放于 `runtimes/<board>/`。 |
| `tools/sdk-config/` + `docs/sdk-config.zh-CN.md` | **直接删除** | 仅维护环境变量 `ICS_SDK_CONFIG` 路径别名，与 `nuttx-sdk` 管理器 100% 重叠。 |
| `tools/bindings/` | **直接删除** | 旧 LVGL 绑定脚本，已被 `modules/LVGL` 的 C# NativeAOT 封装 + XML Source Generator 替代。 |
| `managed/Ics.Rtos/` | **直接删除** | 旧手写 P/Invoke（CAN/UART/Net/DMA），统一替换为 `NuttX.Typed` + `NuttX.Lvgl`。 |
| `tools/sdk-publish/`、`ide/`、`samples/` 旧产物 | **直接删除** | 旧 NuGet 缓存篡改脚本（.NET 10 已无需）、过期 VS Code 硬编码配置与脏构建残留。 |

### 2.2 `ics_out_of_tree_in_reg_mode` 模块化收编（仅复制至内部私有仓，不污染开源仓）

原 `ics_out_of_tree_in_reg_mode` 保持只读不动；按职责精选复制至**内部闭源源码仓**，接入统一的 `csconfig-package.json` + `module.json` + 资源树 `new` 体系：

| 归属仓库 | 模块 ID | 资源树实例化 | 职责边界 |
|---|---|---|---|
| **开源** `modules/DotNet` | `DotNet.typed-sdk`（已有） | `new DotNetTypedSdk(kernel)` | 开源强类型驱动 C ABI Bridge + `NuttX.Typed` |
| **内部闭源仓** | `ICS.nativeaot-runtime`（新增） | `new NativeAotRuntime(kernel, layout)` | 闭源 NativeAOT C++ Runtime（GC/EH/Unwind）、Multiple-Link Thunk 跳板、Loader 核心、**板级运行时二进制包自动导出器**（纯写 `build/runtime-package/`） |
| **内部闭源仓** | `ICS.igdbxrpc`（新增，可选） | `new IgdbXrpc(kernel, transport)` | EmbedXrpc 硬件/托管调试桥，通过资源树显式绑定 UART/USB 外设，消灭路径硬编码 |
| **内部闭源仓** | `ICS.fw-upgrade`（新增，可选） | `new FwUpgrade(kernel, storage)` | PackV13 校验、`hpatchlite` 差分升级与 `ics_crypto`，与 Loader 核心解耦 |
| *(删除)* | `init_user_project.py`、`Mono/`、`IcsSdkConfig/`、`builtin_list.h` 手工补丁 | **直接删除** | 彻底消除 CMake Registry、旧 Kconfig 侵入与手写内置命令补丁 |

> **板级冻结 ABI 导出符号表机制**：`ICS.nativeaot-runtime` 仅内置初始化模板 `export_functions.base.sym`；每个具体板级固件工程在 `app/export_functions.sym` 中维护**唯一一份手工有序、只允许末尾追加（append-only）**的完整 ABI 导出符号表（严禁在中间插入、重排或删除已有符号，以保证 Thunk 跳板地址绝对稳定）。CMake 按 `ICS_NATIVEAOT_EXPORT_FUNCTIONS_SYM` → `app/export_functions.sym` → `../export_functions.sym` → `export_functions.base.sym` 顺序解析，直接生成 Thunk 跳板与 `nuttx_symbols.ld`，彻底消除自动多文件拼接导致的符号槽位漂移风险。

---

## 3. 板级运行时包（Board Runtime Package）标准契约

每块支持纯 C# 应用开发的开发板，发布一个独立、自描述的 `kind: "dotnet-runtime"` 目录/包（由 Stage-1 固件工程一键导出到 `build/runtime-package/<board-id>/`，也可由厂商预编译后直接推送至 GitHub/Gitee 供 `catalog.json` 分发）：

```text
<BoardRuntimeRoot>/
├── runtime-board.json             # ★ 权威元数据（SDK 管理器 + Stage-2 构建共同消费）
├── nativeaot-layout.json          # RAM / XIP 地址区间、对齐、镜像头大小、支持模式矩阵
├── linker/
│   └── nuttx_symbols.ld           # 与底座固件严格成对的绝对地址符号表
├── libs/
│   ├── libics_csharp_pinvoke.a    # + 6 个 PAL 静态库 (+ 可选 liblvgl.a 等)
│   └── ...
├── include/
│   └── apps/ics/NativeAot/loader/ # 仅需 nativeaot.h / OsAotVersion.h 等极简胶水头
├── runtime/
│   └── ics_nuttx_aot_runtime_enc.bin # 仅发布加密底座固件（★ 严禁发布 nuttx.elf 与明文底座固件）
└── config/
    └── product.csconfig              # （可选）底座配置快照，供追溯
```

> **知识产权与保密铁律**：面向客户分发的板级运行时包（`ICS.<board>.Runtime`）**严禁包含 `nuttx.elf`（或任何含调试符号的底座 ELF）及未加密的明文底座二进制**；`runtime/` 目录仅允许存放经加密打包后的烧录固件（如 `ics_nuttx_aot_runtime_enc.bin`），`nuttx.elf` 仅保留在内部构建机归档，绝不对外分发。

### `runtime-board.json` Schema（v1）

```json
{
  "schemaVersion": 1,
  "id": "ICS.stm32h723.Runtime",
  "version": "1.0.0",
  "displayName": "ICS STM32H723 (.NET NativeAOT Runtime)",
  "description": "Prebuilt NuttX + .NET 10 NativeAOT base runtime for ICS STM32H723ZG board.",
  "board": "ics-stm32h723zg",
  "arch": {
    "targetArch": "arm",
    "cpuFlags": ["-mcpu=cortex-m7", "-march=armv7e-m", "-mfpu=fpv5-d16", "-mfloat-abi=hard", "-mthumb"],
    "defines": ["STM32H7", "STM32H723xx"]
  },
  "supportedImageKinds": ["Full", "FrozenCore", "UserApp"],
  "supportedExecModes": ["RAM", "XIP"],
  "includedLibraries": ["NuttX.Typed", "NuttX.Lvgl"],
  "baseFirmwareHash": "sha256:..."
}
```

- **彻底解耦芯片硬编码**：Stage-2 `templates/CMakeLists.txt` 直接从 `runtime-board.json` 读取 `arch.cpuFlags` 与 `arch.defines`；新增 743、753 或其他芯片架构时，无需修改 `Nuttx.NativeAot.Sdk`。
- **防误配校验**：`includedLibraries` 记录该底座固件编入了哪些原生库（例如是否带 `LVGL`），向导与构建期可据此提前提示。

---

## 4. 统一扁平 SDK 布局与 VS 2026 极简开发者体验

### 4.1 统一扁平 SDK 目录布局与「C# AOT SDK」管理标签页

`nuttx-nativeaot-sdk` 采用**单一版本、零嵌套、全自包含**的扁平目录结构：

```text
%LOCALAPPDATA%\NuttxSdk\nativeaot-sdks\<NuttxSdkVersion>\
├── sdk.json                       # 统一 SDK 元数据（id / version / displayName / description）
├── build/
│   ├── msbuild/Nuttx.NativeAot.targets
│   └── nativeaot/{templates,src}/
├── tools/
│   ├── binmake/
│   ├── boot-manifest/
│   └── nativeaot-link/
├── toolchain/                     # .NET 10 NativeAOT ILC + ARM runtime/BCL（0 .pdb）
│   ├── compiler/ilc.exe
│   └── runtime/linux-arm/net10/{Debug,Release}/{lib,native}/
└── runtimes/
    ├── stm32h723/                 # runtime-board.json + nativeaot-layout.json + linker/ + libs/ + runtime/*_enc.bin
    └── stm32h743-aot-base/        # 新增板卡直接并列追加
```

- **Catalog 独立声明**：`catalog.json` 将 `Nuttx.NativeAot.Sdk` 从普通 NuGet `packages` 数组中移出，置于顶层专用 `nativeaotSdks` 数组，避免与固件模块混淆。
- **SDK 管理器「C# AOT SDK」专用标签页**：GUI 与 CLI 提供独立的 **«C# AOT SDK»** 管理入口，直接从 `catalog.json` 的 `nativeaotSdks` 拉取/切换版本并安装至 `%LOCALAPPDATA%\NuttxSdk\nativeaot-sdks\<version>\`，同时列出该版本内置的所有 `runtimes/<board>/` 可用板卡，无需 NuGet 壳包与 NTFS Junction。

### 4.2 C# 客户的极简工程文件（单行标准 `<Import>` + 板卡名选择）

```xml
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>net10.0</TargetFramework>
    <ImplicitUsings>enable</ImplicitUsings>
    <Nullable>enable</Nullable>
    <PublishAot>true</PublishAot>
    <RuntimeIdentifier>linux-arm</RuntimeIdentifier>
    <NuttxSdkVersion>1.0.0</NuttxSdkVersion>
    <NuttxBoard>stm32h723</NuttxBoard>
    <NuttxAotImageKind>UserApp</NuttxAotImageKind> <!-- Full | FrozenCore | UserApp -->
    <NuttxAotExecMode>RAM</NuttxAotExecMode>       <!-- RAM | XIP -->
  </PropertyGroup>

  <Import Project="$(LocalAppData)\NuttxSdk\nativeaot-sdks\$(NuttxSdkVersion)\build\msbuild\Nuttx.NativeAot.targets" />

  <ItemGroup>
    <PackageReference Include="NuttX.Typed" Version="1.0.0" />
    <PackageReference Include="NuttX.Lvgl" Version="9.6.1" />
  </ItemGroup>
</Project>
```

> `Nuttx.NativeAot.targets` 根据 `$(MSBuildThisFileDirectory)..\..` 自动推导 `NuttxNativeAotSdkRoot`，直接将 `IcsToolchainDir` 指向 `$(NuttxNativeAotSdkRoot)\toolchain`、将 `IcsBoardSupportPackage` 指向 `$(NuttxNativeAotSdkRoot)\runtimes\$(NuttxBoard)`；若 `NuttxBoard` 为空或目录不存在，将在构建初期直接报错并列出当前 SDK 中所有可用板卡。

### 4.3 VS 2026 新建向导与上下文右键菜单自动分流
1. **统一新建入口 (`NuttX Project`)**：点开 WPF 新建向导后，顶层提供清晰的两大工程类别：
   - **NuttX 固件工程（C / 资源树 / 内核）**：基于开发板模板或芯片创建 → 生成资源树 `.csproj` + `CMakeLists.txt` + `.Native.vcxproj`。
   - **NuttX C# 应用工程（纯 .NET App）**：列出已安装的 `dotnet-runtime` 板包（723 / 743 / 753...），勾选镜像类型（`UserApp` / `Full`）、运行区（`RAM` / `XIP`）与纯 C# 库（`NuttX.Typed`、`NuttX.Lvgl`），一键生成上述极简工程与 `Program.cs`。
2. **右键 `NuttX SDK ▸` 菜单自动按工程类型适配**：
   - 识别到 **固件工程**（引用 `Nuttx.Sdk` / 存在 `CMakeLists.txt`）：显示 `Compile DTB`、`Open CSConfig`、`Build Firmware`、`Sync C/C++ IntelliSense`、`Clean Firmware Build`、`Open Output Folder`。
   - 识别到 **C# 应用工程**（引用 `*.Runtime` / `Nuttx.NativeAot.Sdk`）：自动隐藏 DTB / CSConfig / C++ 同步，聚焦显示：
     - **Build C# ARM App (`ILC + Link`)**（执行 `dotnet publish -r linux-arm -c <Config>`，实时流式输出到 `NuttX SDK` 频道并汇总 `.elf` / `.bin` / `.pack.bin` 产物大小）
     - **Clean AOT Build**
     - **Open Output Folder**

---

## 5. 分阶段实施路线（建议顺序）

| 阶段 | 工作包 | 目标与验收标准 |
|---|---|---|
| **Phase 1（最快打通 C# 客户体验）** | 1. 整理 `Nuttx.NativeAot.Sdk`（删旧包袱、去 `templates/CMakeLists.txt` 芯片硬编码改为读 `runtime-board.json`）<br>2. 将现有 `stm32h723_public` 规范为首个标准板包 `ICS.stm32h723.Runtime`（补 `runtime-board.json`） | `sdk-manager` 可注册两者；极简 15 行 `.csproj` 执行 `dotnet publish -r linux-arm` 一键产出 `Full.elf` / `UserApp.elf` / `.pack.bin` |
| **Phase 2（VS 2026 极简闭环）** | 1. `sdk-manager` 扩展 `dotnet-runtime` 与 `dotnet-aot-sdk` 壳包生成 + 新建 C# 应用工程脚手架<br>2. WPF 新建向导增加「C# 应用工程」模式<br>3. VS 插件右键菜单按工程类型分流并新增 **Build C# ARM App** | 在 VS 2026 里「新建 C# 应用工程 → 选 H723 Runtime → 写 5 行 C# → 右键编译 ARM App ELF」全流程跑通 |
| **Phase 3（打通 Stage-1 底座自动产出）** | 将 `ics_out_of_tree_in_reg_mode` 的 NativeAOT Runtime/Loader 收编为 `ICS.nativeaot-runtime` 服务模块（源码树只读 + 板级手工末尾追加 `app/export_functions.sym` + 自动导出 `build/runtime-package/<board>/`），并拆分可选 `ICS.igdbxrpc` / `ICS.fw-upgrade` | 在固件工程 `board.cs` 写一行 `new NativeAotRuntime(kernel)`，编译固件自动产出标准 `ICS.stm32h743.Runtime` 并可被 Phase 1/2 直接消费 |
