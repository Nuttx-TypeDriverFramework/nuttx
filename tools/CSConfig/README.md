# CSConfig 软件配置

CMake 板级工作区命令从客户工程根目录运行，其余 CLI 示例从 NuttX 源码根目录运行。需要 .NET 10 SDK 和 PATH 上的 CMake。仅 `merge` 额外需要 NuttX 原有的 `olddefconfig` 及对应 Kconfig 环境。

从任意空目录创建用户工程，或分别选择注册的内核、apps 和板，请使用[用户工程注册与初始化说明](ProjectInit/README.md)。

## 从板级构建目录打开 menuconfig

Windows 上安装 .NET 10 SDK、Python 3、CMake 和 Ninja。在**客户工程根目录**（包含 `nuttx`、`apps`、`modules` 的目录）运行。以下命令把板级配置工作区建在 `A`。

```powershell
cmake -S . -B A -G Ninja -DCSCONFIG_BOARD=ics-stm32h723zg:typed-base
cmake --build A --target menuconfig
```

窗口使用 configure 选定的板级模型。按 Ctrl+S 将显式选择保存到 `A/csconfig-user.json`。再次执行同一条 `menuconfig` 命令会恢复选择。需要配置头时，在保存后运行以下命令。

```powershell
cmake --build A --target config-header
```

H723 当前接入 UART 软件配置。configure 运行该板的 `host/board.cs`，将设备树事实写入 `A/board-tree`，供编辑器和导出程序共同读取。生成的 UART 配置头为 `A/include/csconfig/uart-config.h`。该文件只覆盖当前接入的软件菜单。需要整份 H723 固件配置时，沿用现有固件构建入口。

每个板级配置使用独立目录。例如 `cmake -S . -B B -G Ninja -DCSCONFIG_BOARD=sim:nsh` 创建 sim/nsh 工作区，对其执行 `config-header` 生成 `B/include/nuttx/config.h`。生成目标可独立运行，首次保存前使用板级默认值。两项目标都只运行 PC 工具。同一目录重跑 configure 会保留用户选择，试图改板会报错。

`csconfig-workspace.json` 的 v1 字段是 `formatVersion`、客户源码根绝对路径 `sourceRoot`、板和配置名 `boardConfig`。每次打开和导出时，工具都会用该标识重新加载板级模型，再应用同目录的用户选择。这些构建目录依赖所记录路径上的客户源码树。configure 将编译好的 PC 工具放在各自的 `host-tools` 目录。修改 C# 配置描述或编辑器源码后，重跑第一条 configure 命令即可刷新。

### 用已保存的配置生成原生构建清单

完整的 sim 工作区运行 `config-header` 时，会从同一份已保存选择生成 `.config` 和 `include/nuttx/config.h`。原生 NuttX CMake 可以直接接收工作区目录。下面在含有 `nuttx`、`apps` 和 sim 工作区 `B` 的目录执行，`native` 是独立的原生构建目录。

```powershell
cmake --build B --target config-header
cmake -S nuttx -B native -G Ninja -DBOARD_CONFIG=sim:nsh "-DNUTTX_APPS_DIR=$PWD/apps" "-DNUTTX_CSCONFIG_DIR=$PWD/B"
```

Windows 的 MSVC 环境使用 x64 Developer PowerShell，并在上面的 configure 命令加上 `-DCMAKE_MSVC_RUNTIME_LIBRARY=` 以兼容 ASM 目标。每次修改后先保存，再运行以上两条命令，原生 apps 的 `if(CONFIG_...)` 将读取新的有效值。H723 的 UART 专用配置只导出 `uart-config.h`。
## 完整 C# 配置树

完整目录编辑器和 `ConvertedRuntime` CLI 共用用户配置保存与恢复服务。使用 `--save-user product.json` 保存已编辑的符号，用 `--load-user product.json` 在当前配置树加载后再导出头文件。文件格式、删项与 choice 成员替换规则、可复制命令见[用户配置说明](ConvertedRuntime/UserConfig.md)。

## LibDSP 独立子菜单的编辑和导出

Windows 图形入口见 [WPF 说明](Wpf/README.md)。以下独立子菜单 CLI 使用 UTF-8 JSON 字符串字典。省略的选项取 C# 描述里的默认值。

```json
{
  "CONFIG_LIBDSP": "y",
  "CONFIG_LIBDSP_PRECISION": "2"
}
```

保存为 `choices.json` 后，导出到一个新目录。

```powershell
dotnet run --project tools/CSConfig/CSConfig.csproj -- generate libdsp choices.json ../out-libdsp
```

输出为 `.config` 和 `include/nuttx/config.h`。内置 `libdsp` 仅描述 `libs/libdsp/Kconfig` 的四个符号，因此这个独立输出只覆盖 DSP 菜单。禁用且不可见的子项省略，显式 `n` 写为 `#undef`，`m` 写为 2。配置头由现有 `cmake/nuttx_mkconfig.cmake` 生成，沿用入口函数等特殊去引号字段及 RAM/FLASH 地址推导。直接将输出目录设为已有源码或构建目录会报错。发布期间先在同一文件系统的临时目录生成两项产物，成功后一起移动。

## 用完整基线校验并重发

```powershell
dotnet run --project tools/CSConfig/CSConfig.csproj -- generate libdsp choices.json ../out-verified ../build/.config
```

提供**完整且已求值**的 `.config`。程序逐项核对 C# 描述求值结果与基线。全部符合时，逐字节复制基线，使用相同基线生成完整配置头。差异会报告符号并停止发布。板级身份取自基线的 `CONFIG_BASE_DEFCONFIG`，缺失时读取该基线旁边配套生成的 `include/nuttx/config.h`。配置完整性取决于调用方传入的基线，板级稀疏 `defconfig` 不能用于此步骤。

## 修改完整基线中的软件菜单

```powershell
dotnet run --project tools/CSConfig/CSConfig.csproj -- merge libdsp choices.json ../out-updated ../build/.config . ./Kconfig
```

在原有板级 Kconfig 环境中运行，沿用已有配置工作目录、实际 Kconfig 根以及 `APPSDIR`、`APPSBINDIR`、`BINDIR`、`EXTERNALDIR`、`EXTERNAL_APPSDIR`、`DRIVERS_PLATFORM_DIR`。已有 CMake 构建的 `olddefconfig` 目标记录了这些环境值；使用模块根的产品传入其生成的根 Kconfig 路径。命令自行将 `KCONFIG_CONFIG` 指向临时副本。

程序先用旧求值器重放整份基线，检测根或环境不符。随后用 C# 描述求得的**整组设置**替换该菜单，JSON 未列出的菜单项恢复其描述默认值。未迁移符号作为原有输入保留，最终值由原有 Kconfig 的依赖及反向选择决定。再次求值后逐项检查 C# 模型的所有输出；例如旧菜单反向 `select LIBDSP` 与请求冲突时拒绝发布。有效配置发生变化会给 `CONFIG_BASE_DEFCONFIG` 标记 `-dirty`。原源码树、基线、现有构建目录均可继续走原 Make/CMake 配置路径。CSConfig 是独立发布入口，切换正式固件的配置输入需要产品构建侧显式采用相应产物。

## 板级事实联动样例

从 NuttX 根目录运行。输入目录由板级作者工具生成，其中包含 `hardware-facts.json` 与 `generated/typed/ics_h723_uart_selected.h`。软件配置只读取这两个文件。板级样例的生成命令见 [staging 说明](Staging/README.md)，图形界面入口见 [WPF 说明](Wpf/README.md)。

```powershell
dotnet run --project tools/CSConfig/CSConfig.csproj -- stage ../Temp/csconfig-staging/irq ../Temp/csconfig-preview/staging/dma-off.json ../out-irq
dotnet run --project tools/CSConfig/CSConfig.csproj -- stage ../Temp/csconfig-staging/dma ../Temp/csconfig-preview/staging/dma-on.json ../out-dma
```

IRQ 板允许关闭软件 DMA，输出 `#undef CONFIG_OS_DMA`。UART 选择 TX DMA 的板要求软件 DMA 为 `y`。给第二条命令传入 `dma-off.json` 会报出板名及 RX/TX 方式，返回 1。两个成功样例均输出 `#define CONFIG_OS_UART 1`。这里的 `CONFIG_OS_*` 是 staging 软件开关。调用方可以在 `../Temp/csconfig-preview/staging/run.log` 查看三种组合的实际命令与退出状态，在相邻的 `irq/include/nuttx/config.h` 和 `dma/include/nuttx/config.h` 查看输出。

## 接入产品描述

用 .NET 10 类库引用 `Model/CSConfig.Model.csproj`，编写一个具有公开无参构造函数的公开 `IConfigDescription` 实现，在 `Define(ConfigSchema)` 中声明产品的软件符号。将入口参数 `libdsp` 换成编译后的描述程序集路径。CLI 要求该程序集恰好导出一个具体描述类型。本仓内置迁移范围见 [LibDsp.cs](Descriptions/LibDsp.cs)；完整产品输出需要产品描述覆盖全部所需符号，或通过完整基线模式发布。

`ConfigSchema` 支持 bool、tristate、int、hex、string、布尔 choice 和 AND 依赖。C# 描述负责其声明的菜单，旧树上的 select、imply、条件默认值等由迁移合并模式交回旧求值器。WPF 和 CLI 调用同一 `ConfigPublication` 类；组件分为 `Model`、`Descriptions` 和 `Publishing`，可引用到其他主机程序。

## 主机验证

```powershell
dotnet build tools/CSConfig/CSConfig.csproj
python tools/CSConfig/Tests/test_publication.py
```

测试在临时目录使用真实 DSP 菜单和一个反向选择的消费方，核查迁移合并、冲突拒绝、旧目录保护、配置头字符串、去引号、三态与地址推导。
