# CSConfig 软件配置与可执行设备树宿主

CMake 板级工作区命令从客户工程根目录运行，其余 CLI 示例从 NuttX 源码根目录运行。需要 .NET 10 SDK、Python 3.10+ 和 PATH 上的 CMake / Ninja。整个软件配置求值、设备树编译与产物导出均在构建目录本地 `<build>/tools/csconfig` 的纯 C# 单一宿主 `CSConfig.Runtime` / `CSConfig.Wpf` 中完成，构建期零 Kconfiglib 依赖、零 `AppData` 隐藏缓存污染。

从任意空目录创建用户工程，或分别选择注册的内核、apps 和板，请使用 [用户工程注册与初始化说明](ProjectInit/README.md)。

## 严格因果顺序与正交四命令流水线

对带设备树的硬件板（如 `ics-stm32h723zg`）：
1. **DeviceTree 先行（同进程 Stage 1）**：`CSConfig` 在同一 .NET 10 进程内编译并执行板级设备树（`board.cs` 实现的 `IBoardDefinition`），在内存中构造 `IPlatformHardware`（含只读客观身份与 `*_HAVE_*` 能力符号 `ConfigSymbols`、外设框架依赖 `ConfigRequirements` 与多态 `IDeviceNode` 实例，零 JSON 中转）。
2. **`CSConfig` 响应式求解与正交导出（同进程 Stage 2）**：`CSConfig` 以芯片中立、外设中立方式读取内存中的 `IPlatformHardware`，解锁对应的编译 ABI、步进勘误与硬件单元启用策略菜单，结合板级 `defconfig`（原生支持递归 `#include`）完成纯 C# 响应式求值，并按以下四条正交命令工作：
   - **`cmake -S . -B build -G Ninja`**：仅在 `build/tools/{csconfig,packages,cache}` 构建本地宿主工具并初始化工作区描述符，不预生成 `config.h`、`.config`、`hardware.cmake` 或 `generated/typed/*`，且不把 `product.csconfig` 挂入外层 `CMAKE_CONFIGURE_DEPENDS`。
   - **`cmake --build build -t menuconfig`**：纯 `.csconfig` 意图编辑器（未修改关闭绝不写盘；文件已存在且未修改时保存按钮禁用）。
   - **`cmake --build build -t devicetree`**：独立调用 `export-devicetree --workspace <dir>`，按 `BuiltIn`（C/Header 描述符）或 `ExternalDtb`（二进制 `board.dtb`）Write-If-Changed 更新 `generated/typed/*` 与 `hardware.cmake`（严禁输出 `.dts` 文本，且绝不触碰 `config.h`）。二进制 `.dtb` 可用 `CSConfig.Runtime decode-dtb <file.dtb> [-o <out.json>]` 解码为可读 JSON。
   - **`cmake --build build -t config-header`**：独立调用 `export-header --workspace <dir>`，按 Write-If-Changed 仅生成 `.config` 与 `include/nuttx/config.h`。
   - **`cmake --build build`**：正式固件构建，进入内核编译前通过 `sync-build` 自动按字节级 Write-If-Changed 同步最新设备树产物与 `config.h`，未变更时命中 Ninja `restat = 1` 零文件重编。

## 从板级构建目录使用四命令

按 [用户工程注册与初始化说明](ProjectInit/README.md) 登记内核、apps 和所需模块，在初始化后的用户工程或顶层固件工程目录运行：

```powershell
cmake -S . -B build -G Ninja
cmake --build build --target menuconfig
cmake --build build --target devicetree
cmake --build build --target config-header
```

### 用已保存的配置驱动原生或固件构建

完整的 `sim` 工作区运行 `config-header` 时，会从同一份已保存选择生成 `.config` 和 `include/nuttx/config.h`。原生 NuttX CMake 可以直接接收工作区目录：

```powershell
cmake --build B --target config-header
cmake -S nuttx -B native -G Ninja -DBOARD_CONFIG=sim:nsh "-DNUTTX_APPS_DIR=$PWD/apps" "-DNUTTX_CSCONFIG_DIR=$PWD/B"
```

在 H723 客户固件工程中：
- 默认内联模式（`cmake -S . -B build -G Ninja`）与外置工作区模式（`-DCSCONFIG_WORKSPACE=<已保存 product.csconfig 的工作区>`）统一暴露 `menuconfig`、`devicetree`、`config-header` 与默认固件目标；`cmake -S` 配置期均无需预先存在 `hardware.cmake` 或 `config.h`，在 `cmake --build build` 时由 `sync-build` 自动同步并完成异址包指纹校验与 ARM 固件增量构建。

## 完整 C# 配置树与存档恢复（`System.CommandLine` CLI）

完整目录编辑器（[WPF 说明](Wpf/README.md)）和 `CSConfig.Runtime` CLI 共用同一用户配置保存与恢复服务，全部子命令基于 `System.CommandLine` 定义（支持 `--help`）：
- 在已注册工程运行 `CSConfig.Runtime save-user --workspace BUILD --output product.csconfig` 按 Write-If-Changed 保存完整版本 4 JSON（包含当前模型有效值、显式输入、生效规则来源和项目身份）。
- 运行 `CSConfig.Runtime open-user --user-config product.csconfig --export-header restored.h` 按项目身份恢复并导出头文件。
- 运行 `CSConfig.Runtime decode-dtb board.dtb [-o board.json]` 将标准二进制 FDT 解码为结构化 JSON。
详细文件格式与示例见 [用户配置说明](Runtime/UserConfig.md)。

## 上游 Kconfig 同步转换

上游 `nuttx/` 与 `apps/` 的 `Kconfig` 文件完整保留以支持低冲突合并；同步转换脚本位于 `Convert/convert.py`：

```powershell
python -B nuttx/tools/CSConfig/Convert/convert.py --sync-upstream --check
```
