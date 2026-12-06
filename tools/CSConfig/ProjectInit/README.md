# 用已安装的包创建 CSConfig 工程

Windows 上需要 Python 3.10 或更新版本、.NET 10 SDK、CMake 和 Ninja。以下命令可在同一 PowerShell 窗口执行。每个路径都可以换成本机实际安装位置。

## 注册、初始化、配置与构建

```powershell
$sdk = 'D:/Project/ICS_NUTTX_NATIVEAOT_CUSTOMER'
$cli = "$sdk/nuttx/tools/CSConfig/ProjectInit/project.py"
python -B $cli register "$sdk/nuttx" "$sdk/apps" "$sdk/modules/ST" "$sdk/modules/Winbond" "$sdk/modules/Motorcomm" "$sdk/modules/ICS"
python -B $cli list --modules

$product = "$env:TEMP/MyH723Product"
python -B $cli init $product --kernel NuttX-ICS@1.0.0 --apps NuttX-Apps@1.0.0 --board ICS.stm32h723zg --config nsh
cmake -S $product -B "$product/build" -G Ninja
cmake --build "$product/build" --target menuconfig
cmake --build "$product/build" --target dtb
cmake --build "$product/build" --target config-header
cmake --build "$product/build"
```

`register` 读取包根的 `csconfig-package.json`。包可以位于任意磁盘或目录名下，独立注册，多个工程共享同一份注册记录。

## 包清单与模块元数据规范

### 1. `csconfig-package.json`（纯目录索引）

每个包根通过 `csconfig-package.json` 声明 `id`（禁止含 `.`）、`kind`（`kernel` / `apps` / `modules`）、`version`（该包及包内所有模块的唯一 SemVer 版本源）和可选 `displayName`。模块包通过 `modules` 字符串数组列出相对模块目录路径（解析器自动拼接 `/module.json`）：

```json
{
  "kind": "modules",
  "id": "Utilities",
  "version": "1.0.0",
  "displayName": "Utilities",
  "modules": [
    "trace"
  ]
}
```

### 2. `module.json`（极简自包含）

模块目录中的 `module.json` 声明规范发布者身份 `id`（强制以所属包名 `<PackageId>.` 为前缀，如 `ST.stm32h7`、`Winbond.w25qxx`、`ICS.stm32h723zg`）、`kind`（`soc` / `board` / `driver` / `service`）以及可选字符串数组 `depends`（如 `["ST.stm32h7", "Winbond.w25qxx", "Motorcomm.yt8512h"]`，支持 `"<id> >=<ver>"` 最低版本约束）：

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

目录路径均采用零配置默认约定（必要时可在 `module.json` 中显式覆写）：

- **`soc`**：`devicetree/`（芯片模型）、`host/`（Roslyn 进程内编译的节点工厂）、`native/chip/`（原厂 HAL 与芯片驱动 CMake 入口）、`native/include/`（公开头文件）。
- **`driver` / `service`**：`host/`（Roslyn 直接编译 `host/*.cs`，无需独立 `.csproj`）、`native/include/`、根部极简 `CMakeLists.txt`（通过 `nuttx_add_driver(SOURCES ...)` 声明静态驱动库，自动推导 `<Vendor>::<Name>` 目标）。
- **`board`**：`devicetree/board.cs`（主板硬件与固件级声明，以及可选 `devicetree/derived/*.cs`）、`configs/<profile>.csconfig`（原生 JSON 板级默认基线，如 `configs/nsh.csconfig`）、`native/scripts/flash.ld`、`native/include/board.h`。纯声明式标准板包**零 `CMakeLists.txt`**，默认复用上游架构工具链，无需手写板级打包或工具链模板。[模块源码入口](../../../../modules/README.md)

## 初始化、便携工程与跨机器迁移

`init` 在空目录中创建极简 `CMakeLists.txt`（引入注册表根的 `csconfig-bootstrap.cmake` 并调用 `csconfig_project()`）与 `csconfig-project.json`。也可运行 `python -B $cli init $product` 交互选择：

- 内置 sim 参数为 `--board sim --config nsh`（在工程文件中记为 `{"id": "NuttX-ICS.sim", "profile": "nsh"}`）。
- 存在同名包多版本时，通过 `<PackageId>@<version>` 或 `<PackageId>.<slug>@<version>` 显式消歧。
- 可选功能模块通过 `--feature` 加入，工程文件在 `features` 数组中记录规范模块 ID 并锁定其提供包版本。

将工程的 `CMakeLists.txt` 与 `csconfig-project.json` 纳入版本管理（两者均不含任何本机路径）：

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

换机器后重新注册本机源码包路径，再用原有 `CMakeLists.txt` 和 `csconfig-project.json` 重新 configure 到新 `build` 目录即可直接编译固件。查看 `build/csconfig-inputs.json` 可核对本机实际解析的源码路径。

## 原生 JSON `.csconfig` 与诊断快照

在 `menuconfig` 中按 Ctrl+S 会按字节级 Write-If-Changed 写入 `build/product.csconfig`（打开后未修改直接关闭不会创建或触碰该文件；文件已存在且未修改时保存按钮自动禁用）。

- 板级基线（`configs/<profile>.csconfig`，`kind: "baseline"`）与产品配置（`build/product.csconfig`，`kind: "product"`）均使用**原生 JSON 值类型**（`true` / `false` / 整数 / 字符串），不包含 Kconfig `"y"`/`"n"` 字符串；`product.csconfig` 仅保存精简用户覆盖和与 `csconfig-project.json` 同构的 `project` 身份对象，适合直接纳入客户产品 Git 仓库。
- 完整求值诊断信息由 `export-header` / `sync-build` / `save-user` 按需写出至临时构建产物 `build/config-snapshot.json`（不写入 `product.csconfig`）。
- 仅复制 `product.csconfig` 到另一台已注册对应包的机器，从 WPF 打开时将直接调用 `project.py resolve` 恢复完整可编辑工作区（无需启动 CMake）；缺少匹配包时退回只读检视，补齐包后点击“重试自动恢复”。

## 注册表管理

Windows 默认将注册表保存在 `%LOCALAPPDATA%/NuttX/cmake-packages/csconfig-packages.sqlite3`（可通过环境变量 `CSCONFIG_REGISTRY_ROOT` 覆盖）；注册 `kernel` 包时会同步在注册表根目录维护 `csconfig-bootstrap.cmake`。

常用子命令：

- `register <dir>...`：登记包目录（同一 ID 与版本重复登记同一目录会跳过；登记到另一目录会报冲突）。
- `list [kernel|apps|modules] [--modules]`：列出本机登记的包（加 `--modules` 实时从盘上列出各包声明的模块）。
- `unregister <id>@<version>...`：从本机注册表移除指定包版本。
- `relocate <dir>...`：原路径已移走时，原子替换登记路径（批次中任一包校验失败则回滚整个批次）：

```powershell
python -B $cli relocate "$sdk/modules/ST" "$sdk/modules/ICS"
python -B $cli list modules --modules
```

## H723 独立产物生成、CLI 与固件构建

便携工程在 `cmake -S` 时仅准备宿主工具并初始化工作区描述符，不预先写出 `.config`、`config.h` 或 `generated/typed/*`，且配置阶段无需交叉编译器。可按需独立运行以下构建目标：

```powershell
cmake --build "$product/build" --target dtb            # 生成 build/generated/typed/*、build/hardware.cmake 与 build/dtb/<board>.dtb / -dtb.hex
cmake --build "$product/build" --target config-header  # 生成 build/.config、build/include/nuttx/config.h 与 build/config-snapshot.json
cmake --build "$product/build"                         # Write-If-Changed 同步产物并编译固件（内嵌默认标准 FDT）
```

也可直接调用工作区记录的 `CSConfig.Cli` 执行无界面配置覆盖、导出最小板级基线或解码二进制 DTB：

```powershell
$build = "$product/build"
$hostCli = (Get-Content "$build/csconfig-host.txt" -Raw).Trim()
$userFile = "$build/product.csconfig"
'{"CONFIG_SYSTEM_DD": false}' | Set-Content -Encoding utf8 "$product/edits.json"
& $hostCli --host nuttx save-user --workspace $build --output $userFile --edits "$product/edits.json"
& $hostCli --host nuttx save-baseline --workspace $build
& $hostCli --host nuttx decode-dtb "$build/dtb/ics-stm32h723zg.dtb" --output "$build/board.decoded.json"
```

固件始终走唯一启动路径：主板与衍生板均输出 100% 纯标准 FDT（`0xd00dfeed`），主板默认 DTB 内嵌进固件，外部 DTB 及烧录用 `.hex` 统一输出到 `build/dtb/`（按字节级 Write-If-Changed 更新）。

在 Monorepo 源码根直接构建时，无需预先注册 SQLite 注册表，直接执行：

```powershell
cmake -S . -B build -G Ninja -DBOARD=ics-stm32h723zg
cmake --build build --target menuconfig
cmake --build build --target dtb
cmake --build build
```

如需让 Monorepo 固件构建复用某个已配置的独立便携工作区，在配置命令中追加 `-DCSCONFIG_WORKSPACE="$build"` 即可。
