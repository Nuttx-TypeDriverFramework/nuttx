# 用已安装的包创建 CSConfig 工程

Windows 上需要 Python 3.10 或更新版本、.NET 10 SDK、CMake 和 Ninja。以下命令可在同一 PowerShell 窗口执行。每个路径都可以换成本机实际安装位置。

## 注册、初始化和打开配置

```powershell
$sdk = 'D:/Project/ICS_NUTTX_NATIVEAOT_CUSTOMER'
$cli = "$sdk/nuttx/tools/CSConfig/ProjectInit/project.py"
python -B $cli register "$sdk/nuttx" "$sdk/apps" "$sdk/modules/ST" "$sdk/modules/ICS"
python -B $cli list

$product = "$env:TEMP/MyH723Product"
python -B $cli init $product --kernel NuttX-ICS@1.0.0 --apps NuttX-Apps@1.0.0 --board ICS@1.0.0/ics-stm32h723zg --config typed-base
cmake -S $product -B "$product/build" -G Ninja
cmake --build "$product/build" --target menuconfig
```

`register` 读取包根的 `csconfig-package.json`。本例登记 NuttX-ICS 内核、NuttX-Apps 应用、ST 芯片和 ICS 板四个版本均为 1.0.0 的包。板包和芯片包可以位于不同磁盘。模块包独立注册，项目按板及功能的实际依赖选包。多个项目可以使用同一份注册记录。

ST 的 SoC 清单用 `deviceTreeRoot: "devicetree"` 定位系列、型号、料号 C# 和厂商封装资料，用 `hostProject` 定位编译项目。ICS 板清单的 `deviceTreeAuthor: "devicetree/board.cs"` 选择精确料号并声明板上接线。[模块源码入口](../../../../modules/README.md)

包发布方在清单中提供 `id`、`version`、`kind` 和 `displayName`。显示名可用于交互选择。模块包还在 `modules` 中逐项提供公开名称 `id` 和相对于包根的 `manifest`。例如 ICS 板条目的 `requires` 将 SoC 构建 target 映射到 `{"package":"ST","id":"stm32h7"}`。不同厂商使用相同内部 target 时，这项映射指定所需提供方；可再加 `version` 限定其包版本。使用者通过板名和配置名完成初始化，解析出的 SoC 包版本会一并保存在项目中。

SDK 中的 `modules/ST` 和 `modules/ICS` 分别是两个包根。每个包可以同时发布 SoC、板和服务，也可以只发布服务。例如独立安装的服务包可以用以下 `csconfig-package.json` 声明一个服务，其实现目录 `trace` 提供描述该服务的 `module.json`。

```json
{"formatVersion":1,"kind":"modules","id":"Utilities","version":"1.0.0","displayName":"Utilities",
 "modules":[{"id":"trace","manifest":"trace/module.json"}]}
```

`init` 在空目录中创建 `CMakeLists.txt` 和 `csconfig-project.json`。也可运行 `python -B $cli init $product` 交互选择。内置 sim 的板和配置参数为 `--board sim --config nsh`。安装多版本时用 `包ID@版本` 明确选择。板重名时可像示例一样填写 `包ID@版本/板名`。可选功能通过 `--feature` 选择，工程文件记录选定功能及其提供包。

## 工程迁移和保存

将工程的 `CMakeLists.txt`、`csconfig-project.json` 纳入版本管理。工程文件记录内核、apps 和依赖模块包的 ID 与准确版本，以及板的提供包、名称和配置。换机器后重新运行注册命令，路径改为该机器上的安装目录。再用工程原有的两个文件执行 configure，使用新的 build 目录。查看 `build/csconfig-inputs.json` 可以核对本机实际解析的源码路径。

在菜单中按 Ctrl+S 会按字节级 Write-If-Changed 写入 `build/product.csconfig`（若打开后未做任何修改直接关闭，绝不会创建或触碰 `product.csconfig`；当文件已存在且未修改时，保存按钮自动禁用）。也可只将这个文件复制到其他机器，从 WPF 打开。本机有匹配的包和配置定义时可以继续编辑。缺包或定义不同会进入只读快照，仍可查看上次保存的值。补齐匹配包后点击“重试自动恢复”。

工作区模式下界面仅负责编辑 `.csconfig`，不提供导出头文件的按钮。需要独立检视配置头或设备树产物时，分别运行 `cmake --build "$product/build" --target config-header`（生成 `build/.config` 与 `build/include/nuttx/config.h`）或 `cmake --build "$product/build" --target devicetree`（生成 `build/generated/typed/*` 与 `build/hardware.cmake`；二进制 `board.dtb` 可通过 `decode-dtb` 转为 JSON 检视）。以上命令在 PC 上运行。

Windows 默认把登记保存在 `%LOCALAPPDATA%/NuttX/cmake-packages/csconfig-packages.sqlite3`。`python -B $cli list` 列出本机登记。同一包的多个版本可分别登记；同一个 ID 和版本重复登记同一目录会跳过，登记另一个目录会提示冲突。

此前已登记 ST 和 ICS 的机器，确认两个包已迁到新位置、旧目录已移除后，在原注册表环境执行以下命令。只迁过一个包时只传该包的路径。CLI 验证新包清单的 ID、版本及种类与登记项一致，批次中的任一包有冲突会撤销整个批次。已有工程保留原来的 `csconfig-project.json`，重新 configure 到新 build 目录即可。

```powershell
python -B $cli relocate "$sdk/modules/ST" "$sdk/modules/ICS"
python -B $cli list modules
```

## H723 启动来源与独立产物生成

已注册的 `ics-stm32h723zg:typed-base` 工程在 `cmake -S` 时仅在 `<build>/tools/csconfig` 下准备宿主工具并初始化工作区描述符，不预先写出 `.config`、`config.h` 或 `generated/typed/*`。可按需独立运行 `devicetree` 与 `config-header` 目标：

```powershell
cmake --build "$product/build" --target devicetree
cmake --build "$product/build" --target config-header
```

切换到外部二进制 DTB 可在 `menuconfig` 中选择 **External DTB** 并保存，也可使用基于 `System.CommandLine` 的 `CSConfig.Runtime` 子命令：

```powershell
$build = "$product/build"
$cli = (Get-Content "$build/csconfig-host.txt" -Raw).Trim()
$userFile = "$build/product.csconfig"
'{"CONFIG_BOOT_SOURCE_EXTERNAL":"y","CONFIG_EXTERNAL_DTB_LOCATION":"bootloader:dtb"}' | Set-Content -Encoding ascii "$product/boot.json"
& $cli save-user --workspace $build --output $userFile --edits "$product/boot.json"
cmake --build $build --target devicetree
& $cli decode-dtb "$build/generated/typed/board.dtb" --output "$build/board.decoded.json"
```

已有存档时加 `--user-config $userFile` 即保留其他设置，允许同路径保存。恢复内置并同时交付 DTB 的覆盖文件为 `{"CONFIG_BOOT_SOURCE_BUILTIN":"y","CONFIG_EXPORT_DTB":"y"}`。仅需一次额外导出时运行 `& $cli export-devicetree --workspace $build --export-dtb`。

设备树输出统一位于 `build/generated/typed/`（按字节级 Write-If-Changed 更新，不生成 `.dts` 文本文件）：内置模式提供正式串口只读 C 表与头文件，外部模式提供二进制 `board.dtb`（可用 `decode-dtb` 转为可读 JSON）。

H723 固件工程使用相同的 SDK、ST 和 ICS 模块包，并在固件 CMake 配置命令上加 `-DCSCONFIG_WORKSPACE="$build"`。执行 `cmake --build` 编译固件时自动按 Write-If-Changed 同步设备树与 `config.h`。`ExternalDtb` 可通过 `devicetree` 正常生成并检视 PC 侧 `board.dtb`，当前 H723 ARM 固件链接构建要求选择 `BuiltIn`。
