# SDK 管理器 / 模块体系 设计决策记录

> 状态：讨论中，**尚未动任何代码**。全部问题讨论清楚后再开工。
>
> 说明：本文所有代码、命令、类名、文件名均为**示意性伪代码**，仅用于表达设计意图，不代表最终的 API 或写法。

## 客户开发流程（示意）

```mermaid
flowchart LR
    A["① 装包<br/>SDK 管理器"] --> B["② 建工程<br/>复制模板"]
    B --> C["③ 写资源树<br/>NuGet 选包 + new 外设"]
    C --> D["④ 配置<br/>cmake -t menuconfig"]
    D --> E["⑤ 编译烧录"]
    E -. 改资源树 / 改配置 .-> C
```

| 步骤 | 客户做什么 | 用什么 |
|---|---|---|
| ① 装包 | 勾选内核、apps、芯片、器件、LVGL 等，点安装，装完关闭（也可用命令行） | SDK 管理器 |
| ② 建工程 | 新建一个文件夹，从板子模板复制资源树工程（已带好包引用）、链接脚本、默认配置文件过来 | VS 2026 / VS Code |
| ③ 写资源树 | NuGet 对话框（本地源）勾选要用的包；按原理图 new 外设和软件模块；编译通过即依赖齐全；应用代码写在工程的固定应用目录里 | VS 2026 / VS Code |
| ④ 配置 | 在 VS 右键点 **Open CSConfig**（自动按需初始化工作区，零 CMake 依赖），或命令行 `cmake --build build -t menuconfig`，配置参数后保存 | CSConfig |
| ⑤ 编译烧录 | `cmake --build`，烧录固件 | CMake + 自行安装的交叉编译器 |

第 ③ 步资源树示意：

```csharp
public sealed class MyProduct : BoardDefinition
{
    // 芯片
    var mcu    = new STM32H743XIH6();

    // 系统
    var kernel = new NuttX(mcu);                // 内核：从芯片推导架构
    var apps   = new NuttXApps(kernel);         // apps：NSH 等，依赖内核

    // 外设
    var i2c1   = new I2c("i2c1", mcu.I2C1, scl: mcu.PB8, sda: mcu.PB9);
    var eeprom = new At24c02("eeprom0", i2c1, address: 0x50);
    var lcd    = new RgbPanel("lcd0", mcu.LTDC, ...);
    var touch  = new Gt911("touch0", i2c1, ...);

    // 软件模块
    var ui     = new Lvgl(kernel, lcd, touch);  // 依赖内核、屏幕、触摸；缺任何一个都编译不过
}
```

> 日常修改：改了资源树或升级了包 → 重新执行 `menuconfig`，CSConfig 自动出现新增 / 删除的选项。要复现问题，就说明基于哪个 NuGet 公版版本号，并提供固件启动日志 / `uname` 中的各包版本。

## 内部链路

```text
① SDK 管理器（图形界面或命令行）：git clone 内核、apps、各模块到本机 → 注册为“ID + 版本” → 为每份源码生成壳 NuGet 包放进本地源（壳包依赖由模块自身 C# 工程引用推导）
② / ③ 客户资源树通过壳包引用本机源码，编译即解决依赖
④ cmake configure 不交互：自动 dotnet build（增量，产物写入工程 build/）；`-t menuconfig` 显式打开 CSConfig，按引用加载类型、按 new 出的实例显示选项
⑤ 生成资源树二进制、config.h、C 源码 → 编译固件（C 源码直接取自本机源码目录，生成物只写 build/）
```

## 已定决策

| # | 决策 | 说明 |
|---|---|---|
| D1 | 两个上位机职责分离 | **SDK 管理器**：只负责下载（git clone）、注册，并生成本地壳 NuGet 包，同时提供图形界面与命令行（D23）；**CSConfig**：只做生成（资源树二进制编解码 + C 源码 / `config.h`），不增加任何管理功能 |
| D2 | 硬件依赖由资源树推导 | 资源树里 `new At24c02(...)`、`new W25q256(...)` 等器件类型直接决定硬件依赖，在写资源树阶段就解决 |
| D3 | 软件模块也在资源树里 `new` 出来 | 与外设写法一致，如 `new Lvgl(kernel, lcd, touch)`，构造参数就是它依赖的对象。资源树要编译通过就必须引用对应模块，**引用即依赖**；缺包时编译报错，引导客户去 SDK 管理器安装 |
| D4 | CSConfig 按引用加载、按 `new` 显示 | 资源树工程引用了哪些包，CSConfig 就加载哪些类型；显示哪些配置选项，只看资源树求值结果中实际 `new` 出的实例（见 D22） |
| D5 | 客户不接触模块 ID | 通过显示名、描述来选包；ID 只出现在工程文件中 |
| D6 | `module.json` 增加模块级元数据 | 新增 `version`、`displayName`、`description`；**不加** `keywords`，按名字搜索即可。**每个模块（最小单位）都有自己的版本号** |
| D7 | 客户资源树是独立 C# 工程，板包只提供模板 | 板包提供资源树工程（`board.cs` + 已写好包引用的工程文件，复制后可直接编译）、链接脚本、默认配置文件三份样板，不参与任何编译；客户复制到自己的工程里修改并自行维护。样板头部注明来源板包及其版本，便于客户日后自行比对板包修复。链接脚本**不由芯片包或资源树自动生成**（避免给 CSConfig 增加功能）。现有冗余的 `board.h` 删除 |
| D8 | 选包借用 IDE 自带 NuGet 对话框 | 本地 NuGet 源（不连 nuget.org），无需开发 VS 2026 / VS Code 插件 |
| D9 | 取消手写依赖 JSON | 工程 `features` 与模块间手写 `depends` 均由资源树引用替代 |
| D10 | 一个模块（及内核、apps）= 一个**壳** NuGet 包 | 模块 ID 即包 ID。壳包**不放源码**，只引用本机注册的源码目录。C# 部分（类型 + `CSConfig.cs` 配置菜单）从活的源码增量编译成 DLL；C 源码由 CMake 直接从该目录取用。包和源码可附带 demo / 文档 / 测试，固件只编译 `src/` |
| D11 | 源码是本机的活 git 仓库 | 客户可以 `git pull` 跟随远端，也可以直接修改内核、模块源码及 `CSConfig.cs`；无需打包、无需改版本号 |
| D12 | 改动即时生效 | 编译 / `menuconfig` 前先自动 `dotnet build`（增量），CSConfig 界面加载最新 DLL，新增 / 删除的选项立即出现 |
| D13 | 多份副本并存：注册 = 把一个仓库副本里的每个模块按“ID + 版本”登记 | 每个“模块 ID + 版本”对应一个目录（如 `NuttX-Kernel 12.8.0`、`12.9.0-dev`、`12.8.0-fixspi`）；同版本的修改版用预发布后缀区分；NuGet 对话框中选版本即选目录；不同工程可同时使用不同副本。**公版版本 = 远端不可变的 git tag**（tag 细到模块，如 `at24cxx/v1.0.1`），SDK 管理器安装公版时检出到对应 tag，保证按清单安装（D23）得到相同源码 |
| D14 | 复现以 NuGet 公版版本号为准 | 工程的 `PackageReference` 版本号即锁定。客户 `git pull` 或修改源码属于本地行为，由客户自行负责（与 Zephyr / Linux / NuttX 一致），不强制绑定 commit。复现材料：各包公版版本号 + 客户资源树 + 保存的 `.csconfig` + 固件中的版本信息（D18） |
| D15 | 模块的硬件前提由构造参数保证 | `new Lvgl(kernel, lcd, touch)` 必须传入显示外设对象；资源树里 new 不出显示外设，就编译不过。不在 `module.json` 里另写 |
| D16 | `module.json` 不再包含任何依赖 | 只保留 `id`、`kind`、`version`、`displayName`、`description`；现有 `depends`（包括 `ics-stm32h743xi` 对 `LVGL.lvgl` 的依赖）全部删除。**模块之间的包级 / 版本级依赖以模块自己 C# 工程的引用为唯一来源**（含版本范围，如 LVGL 模块要求内核 ≥ 某版本），SDK 管理器据此生成壳包依赖；版本不兼容与依赖冲突由 NuGet 在编译期报出。模块之间一律以壳包引用（带版本范围）互相依赖，禁止循环依赖，SDK 管理器按依赖拓扑顺序生成壳包 |
| D17 | 只保留本地 NuGet 源作为注册表 | 去掉 `project.py register` 的 sqlite 注册表，“哪个包在哪个目录”只记录在本地 NuGet 源一处 |
| D18 | 各包 git 状态与编译器版本编进固件 | 参照 Linux `LOCALVERSION_AUTO`、Zephyr 启动 banner、NuttX `version.sh`：每次编译对各包 `git describe`，如 `NuttX 12.8.0-5-gabc123-dirty`，连同 GCC 版本一起编进固件（启动日志 / `uname` 可见）。不拦截、不警告，仅让偏离公版一眼可见 |
| D19 | CSConfig 界面显式打开 | configure 阶段不弹界面（保证 IDE 自动 configure 与 CI 无头构建）；只有 `cmake --build build -t menuconfig` 才打开，与 NuttX / Linux 内核一致 |
| D20 | 资源树决定“用不用”，CSConfig 决定“怎么用” | `new Lvgl(...)` 只表示声明启用 LVGL，作用是让 CSConfig 中出现 LVGL 选项；内存池、字体等参数，以及**功能级**依赖（如 LVGL 需要内核某功能），只在 CSConfig 的选项条件中表达；包级 / 版本级依赖只看 C# 引用（D16），两层不重复表达 |
| D21 | 只生成一个 `config.h` | 第三方库配置头（如 `lv_conf.h`）由模块自带，内部把 `CONFIG_LVGL_*` 映射为库自己的宏；CSConfig 不感知任何第三方库 |
| D22 | 一切统一用 `new` 启用，没有特例 | 芯片、内核、apps、外设、软件模块都在资源树里 `new`（如 `new STM32H743XIH6()`、`new NuttX(mcu)`、`new NuttXApps(kernel)`、`new Lvgl(kernel, lcd, touch)`）。new 了才启用，CSConfig 才显示其选项；只引用包不 new 则不显示。模块间依赖（内核依赖芯片、LVGL 依赖内核）写在构造参数里由编译器检查。约束：芯片与内核必须有且只能有一个，在资源树求值时检查。**一份资源树 = 一个操作系统镜像**：SMP 是一个内核，资源树描述全部核心的资源；AMP 是多个内核，每个核心各写一份资源树、各自成为一个工程，只描述本核心的资源 |
| D23 | SDK 管理器同时提供命令行 | 与图形界面等价，如 `sdk-manager install NuttX-Kernel@12.8.0 ST.stm32h7@1.0.0 LVGL.lvgl@9.6.1`，支持按清单批量安装；用于自动编译服务器（CI）、全新机器快速复现和 AI 助手操作。支持直接从客户工程的包引用（含间接依赖）导出清单并一键补齐（如 `sdk-manager install --from-project`） |
| D24 | 以仓库为单位下载注册，以模块为单位定版本、生成壳包 | SDK 管理器按仓库（如 `Memory`）clone 与注册；仓库内每个模块（如 `Memory.at24cxx`、`Memory.w25qxx`）各生成一个壳包，壳包版本取该模块 `module.json` 中的版本。只修一个模块，只升该模块的版本 |
| D25 | 客户自有代码的位置 | 应用代码放在客户工程内的固定应用目录，作为程序入口参与固件编译；客户的私有驱动、私有模块与公版模块走同一套流程（用 SDK 管理器注册、生成壳包、在资源树中 `new`），没有特例 |
| D26 | 参与固件编译的范围由 `new` 决定 | 只编译资源树求值后实际 `new` 出的实例对应模块的 `src/`；应用目录可见的头文件也只来自这些模块。只引用、未 `new` 的模块不参与编译 |
| D27 | 包 = 一个仓库，包内含多个模块 | 术语约定：**包**就是一个 git 仓库（如 `Memory`、`ST`、`LVGL`），**模块**是包里的最小单位（如 `Memory.at24cxx`）。包清单 `csconfig-package.json` 只写 `displayName`（供 SDK 管理器展示）和模块目录列表，删除包级 `version` 等其他所有字段；版本只在模块上 |
| D28 | SDK 管理器是独立工程 | SDK 管理器（命令行 + 图形界面）位于统一工具仓库 `D:\Project\ICS_NUTTX_NATIVEAOT_CUSTOMER\nuttx-sdk-tools\sdk-manager\`，采用 .NET 10 C#（CLI 与 WPF GUI 共用 Core，WPF GUI 支持中英文实时切换），源码与 `vs-extension/` 100% 独立正交，不放在 NuttX 内核仓库中；内核仓库中原有的注册 / 初始化脚本（`nuttx/tools/CSConfig/ProjectInit/`）全部删除或迁出（见 W4） |
| D29 | VS 2026 插件作为统一轻量入口并打出自包含 `.vsix` | 位于同一工具仓库 `D:\Project\ICS_NUTTX_NATIVEAOT_CUSTOMER\nuttx-sdk-tools\vs-extension\`，与 `sdk-manager/`、CSConfig 源码完全正交解耦（各自独立 `.slnx`，零源码引用）；作为 VS 2026 的极薄 IDE 外壳，提供一键打开 SDK 管理器、右键将资源树 DLL 编译为二进制 DTB、以及右键打开 CSConfig；发布时通过 `pack-vsix.ps1` 将 `sdk-manager` 打入自包含 `.vsix` |
| D30 | 配置阶段与 CMake 解耦，`Open CSConfig` 零 CMake 依赖 | 打开 CSConfig 只需 `<Project>.dll` 与 `csconfig-inputs.json`，两者均由 `dotnet build -t:Build,ExportNuttxInputs` 产出，不依赖 CMake 与交叉编译器；在 VS 中右键 **Open CSConfig** 时自动按需初始化/刷新 `build/csconfig` 工作区并弹出配置界面，编译固件阶段再由 CMake 复用该工作区 |
| D31 | 零服务器 Git 静态索引仓库与多镜像源（`nuttx-sdk-catalog`） | 官方维护零服务器纯静态 Git 仓库 `https://github.com/Nuttx-TypeDriverFramework/nuttx-sdk-catalog.git`（仅含 `README.md` 与 `catalog.json`），可直接镜像至 Gitee 或企业内网 Gitea。`catalog.json`（`schemaVersion: 1`）包含 `mirrors`（`[{ "id": "github", "name": "GitHub (Official)", "urlPrefix": "https://github.com/Nuttx-TypeDriverFramework/" }, ...]`，可按需扩展 `gitee` / 内网 `gitea` 镜像）与 `packages`（`[{ "name", "displayName", "description", "repo", "repoUrl"（可选绝对覆盖）, "tag", "modules" }]`）。**URL 解析优先级**：若包声明了绝对 `repoUrl`（如第三方厂商仓库），优先使用 `repoUrl`；否则由当前选定镜像的 `urlPrefix` + `repo` 拼接。**目录拉取容错**：SDK 管理器内置默认索引 URL 列表（默认指向 `https://raw.githubusercontent.com/Nuttx-TypeDriverFramework/nuttx-sdk-catalog/main/catalog.json`），支持多条主备 URL 自动回退及用户自定义内网 Gitea/Gitee 索引 URL。**远端下载分槽布局**：远端包默认克隆至 `<ReposDirectory>\<package>\<tag|default>\` 版本分槽目录，支持同名多版本源码并存 |
| D32 | 双轨客户工程模型（`NuttX Firmware Project` vs `NuttX C# App Project`） | VS 2026 保持单一新建入口 `NuttX Project`，进入 WPF 新建向导后在顶层分选两类工程形态：**固件工程**面向嵌入式 C / BSP / 驱动 / 内核开发者，通过 C# 资源树 + CSConfig + C 应用经 CMake + Ninja + GCC 编译整机底座固件（`nuttx.elf/.hex/.bin` + `.dtb` + 可选底座导出符号表）；**C# 应用工程**面向零 C 门槛的纯 C# 上位机 / 服务端开发者，面向已预烧底座固件（含 NuttX 内核 + NativeAOT 运行时 + GC + 驱动）的目标板，经 ILC 生成 `.o` 并对照板包随附的**导出符号表**链接为轻量独立用户态 App ELF（秒级构建、无需重编内核、支持热部署运行） |
| D33 | 固件工程的 VS 2026 C/C++ 智能提示（`compile_commands.json` → 伴生 Makefile `.vcxproj`） | 内层 CMake 强制开启 `CMAKE_EXPORT_COMPILE_COMMANDS=ON` 生成 `build/kernel/compile_commands.json`；工具自动提取 `-I` / `-isystem` / `-D` / `-include` 写入 `build/intellisense/nuttx-native.props`（位于 `build/` 内不污染 Git），并配一个极薄的 `ConfigurationType=Makefile` 伴生 `<ProjectName>.Native.vcxproj`（编译 100% 转发给 `cmake --build build`，与 `.csproj` 在同一 `.sln` 共存），为 C 客户补齐完整 VS C/C++ 智能提示与 F12 跨模块头文件跳转 |

## 双轨客户工程模型（D32）

> 详细架构、旧 `ICS_CSharpBoardSdk` 与 `ics_out_of_tree_in_reg_mode` 的收编拆分方案、板级运行时包 `runtime-board.json` 契约及分阶段实施路线，见专项设计文档：[NuttX C# NativeAOT 应用工程与双阶段 SDK 架构设计](csharp-app-sdk-architecture.md)。

VS 2026 的新建项目入口统一收敛为单一 `NuttX Project`，进入 WPF 新建向导后，在顶层明确分流两类目标用户与工程形态：

| 维度 | NuttX 固件工程（`NuttX Firmware Project`） | NuttX C# 应用工程（`NuttX C# App Project`） |
|---|---|---|
| 目标用户 | 嵌入式 C 开发者、BSP / 驱动 / 内核工程师 | 纯 C# 上位机 / 服务端开发者（零 C 门槛、不编内核） |
| 选型方式 | 选择开发板模板或芯片 | 选择已预烧厂商底座固件的目标板包（如 `ICS STM32H723 (.NET Runtime)`、`ICS STM32H743 (.NET Runtime)`） |
| 工程内容 | 强类型 C# 资源树（`board.cs`）+ CSConfig + C 应用（`app/*.c`） | 纯 C# 应用源码 + 纯 C# NuGet 包引用（`NuttX.Typed`、`NuttX.Lvgl` 等） |
| 底座前提 | 自身编译产出整机底座 | 目标设备已预烧底座固件（含 NuttX 内核 + NativeAOT 运行时 + GC + 驱动），板包随附**导出符号表（Exported Symbol Table）** |
| 构建流水线 | CMake + Ninja + GCC | NativeAOT 编译器（ILC）生成 `.o` → Linker 对照底座导出符号表链接 |
| 核心产物 | 整机底座固件（`nuttx.elf/.hex/.bin` + `.dtb` + 可选底座导出符号表） | 轻量独立用户态 App ELF（秒级构建、无需重编内核、支持热部署运行） |

```mermaid
flowchart LR
    Entry["VS 2026 新建入口<br/>NuttX Project (WPF 向导)"] --> FW["NuttX 固件工程<br/>board.cs + CSConfig + app/*.c"]
    Entry --> CS["NuttX C# 应用工程<br/>纯 C# + NuttX.Typed / NuttX.Lvgl"]
    FW --> FWB["CMake + Ninja + GCC"]
    FWB --> FWO["整机底座固件<br/>nuttx.elf/.hex/.bin + .dtb<br/>(+ 可选导出符号表)"]
    FWO -. 预烧底座 + 板包导出符号表 .-> CSB
    CS --> CSB["ILC (.o) → Linker 对照导出符号表链接"]
    CSB --> CSO["轻量独立用户态 App ELF<br/>秒级构建 / 热部署运行"]
```

## 固件工程的 VS 2026 C/C++ 智能提示（D33）

固件工程以 `.csproj` 承载强类型资源树与 NuGet 依赖管理，为同时给 C 应用与模块开发者提供满血 VS 2026 C/C++ 智能提示与 F12 跨模块头文件跳转，采用基于精确编译数据库的零污染伴生方案：

1. **强制导出编译数据库**：`nuttx/cmake/nuttx_module_sdk.cmake` 向内层 `ExternalProject_Add` 固定传入 `-DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=ON`，由 Ninja / CMake 产出权威的 `build/kernel/compile_commands.json`。
2. **自动生成 IntelliSense 属性表**：工具从 `build/kernel/compile_commands.json` 自动提取 `-I`、`-isystem`、`-D`、`-include` 等真实编译参数，写入 `build/intellisense/nuttx-native.props`（全部位于 `build/` 构建目录内，不污染 Git 源码树）。
3. **极薄伴生 Makefile `.vcxproj`**：在解决方案 `.sln` 中与资源树 `.csproj` 共存一个极薄的 `ConfigurationType=Makefile` 伴生工程 `<ProjectName>.Native.vcxproj`，引入 `build/intellisense/nuttx-native.props` 驱动 VS C/C++ IntelliSense 引擎，同时其构建 / 清理命令 100% 转发给 `cmake --build build`，不引入第二套构建逻辑。

## 实施清单（粗粒度）

按顺序推进，每一步完成后都应能编译通过。

| # | 工作包 | 内容 | 对应决策 |
|---|---|---|---|
| W1 | 元数据清理 | `module.json` 改为 `id` / `kind` / `version` / `displayName` / `description`，删除全部 `depends`；`csconfig-package.json` 只留 `displayName` + 模块列表；删除冗余 `board.h`；撤掉 `ics-stm32h743xi` 对 LVGL 的依赖与 `nsh.csconfig` 开关 | D6 D7 D16 D27 |
| W2 | 模块 C# 工程化 | 内核、apps、每个模块各有一个 C# 工程（类型 + `CSConfig.cs` 配置菜单），模块之间用工程引用表达依赖 | D10 D16 D24 |
| W3 | 资源树统一 `new` | 芯片、内核、apps 改为 `new`；求值时检查芯片 / 内核唯一；CSConfig 按引用加载、按 `new` 显示选项；固件只编译被 `new` 的模块 | D4 D20 D22 D26 |
| W4 | SDK 管理器命令行 | 在**独立仓库**中实现：按 tag clone、注册、生成壳包、维护本地 NuGet 源、`--from-project` 补齐。同时删除 `nuttx/tools/CSConfig/ProjectInit/`：`registry.py`（sqlite）、`project.py` 全部子命令（`register` / `relocate` / `unregister` / `list` 挪入 SDK 管理器，`init` 由复制模板替代，`resolve` 由 NuGet 还原 + 资源树求值替代）、`Project.cmake.in` 与 `csconfig-bootstrap.cmake`（工程 CMake 入口移入板模板）；`module_catalog.py` 的模块目录约定逻辑迁入 SDK 管理器用于生成壳包。内核保留 `nuttx/cmake/nuttx_module_*.cmake`，输入改为“被 `new` 的模块及其源码目录” | D1 D13 D17 D23 D28 |
| W5 | 构建链路 | configure 自动增量 `dotnet build`（产物只写 `build/`）；`menuconfig` 目标；C 源码路径取自壳包；核实构建不写源码树 | D12 D19 约束 |
| W6 | 版本信息 | 各模块 `git describe` 与 GCC 版本编进固件 | D18 |
| W7 | 板模板 | 每块板子提供资源树工程（含包引用）、链接脚本、默认配置三份样板，头部注明来源 | D7 |
| W8 | LVGL 作为首个样板模块 | 按新体系迁移：`new Lvgl(kernel, lcd, touch)`，`lv_conf.h` 高频选项接入 CSConfig | D20 D21 |
| W9 | SDK 管理器图形界面 | 在 `nuttx-sdk-tools/sdk-manager` 的 Core 库之上做美观现代的 WPF 勾选安装界面 | D1 D28 |
| W10 | 端到端验证 | 在 `ics-stm32h743xi` 上按“客户开发流程”从零走一遍：装包 → 建工程 → 写资源树 → menuconfig → 编译烧录 | 全部 |
| W11 | VS 2026 插件 | 实现 VS 2026 扩展：资源树工程编译为 DLL 后，提供右键菜单一键编译生成二进制 DTB | D29 |

## 后续议题

- AMP 多核工程之间共享的资源（核间共享内存、IPC 通道）放在哪里保持一致，待后续讨论，不阻塞开工。

## 约束

- 交叉编译工具链（如 `arm-none-eabi-gcc`）不由 SDK 管理器提供，客户自行安装。
- 编译过程**禁止写入任何源码目录**（多工程共享同一份源码），所有生成物（`config.h`、目标文件、模块 C# 部分编译出的 DLL 与中间文件等）只写入工程 `build/`，多工程并发编译互不干扰。需逐一核实内核构建无源码树内写入。

## 待讨论

- （暂无）
