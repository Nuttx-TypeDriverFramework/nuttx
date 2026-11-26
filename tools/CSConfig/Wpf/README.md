# CSConfig 配置编辑器（Windows）

打开发布目录中的 `CSConfig.Wpf.exe` 即可启动编辑器。发布版需要 Windows 上的 .NET 10 桌面运行时。若从源码运行，请安装 .NET 10 SDK，在 NuttX 源码根目录执行：

```powershell
dotnet run --project tools/CSConfig/Wpf/CSConfig.Wpf.csproj
```

## CSConfig.cs 配置目录

启动编辑器后点击首页的“打开配置文件…”，选择已有的 `.csconfig`。编辑时使用工具栏的“打开配置…”或 Ctrl+O 可切换文件。若当前编辑尚未保存，窗口会先询问是否放弃更改。

首次为已注册内核、apps 并完成 CMake configure 的项目创建配置时，在首页点击“从已配置项目新建配置…”，选择该项目的 build 目录。编辑器从板基线和默认值创建未命名文档，首次保存会询问文件名。通过 `cmake --build build --target menuconfig` 或 `--workspace <目录>` 启动则使用该工作区的 `product.csconfig`（若打开后未做任何修改直接关闭，绝不创建或触碰 `product.csconfig`）。该文件尚未创建时使用板基线，首次按 Ctrl+S 可在该目录创建它；文件已存在且未修改时，“保存”（Ctrl+S）按钮自动禁用（Dirty Gate），避免无意义重写文件。

“保存”（Ctrl+S）按字节级 Write-If-Changed 原子写入状态栏显示的当前文件。“另存为”（Ctrl+Shift+S）写入所选 `.csconfig` 后，将它设为当前文件。之后修改配置并按 Ctrl+S 继续写这份文件。构建工作区默认使用 `product.csconfig`。若要让构建使用另一份配置，可打开它并另存为该 build 目录的 `product.csconfig`。工作区模式下界面隐藏“导出”按钮，需要独立检视配置头或设备树产物时分别运行 `cmake --build build --target config-header` 或 `cmake --build build --target devicetree`。

用文本或 JSON 编辑器打开 `product.csconfig`，可以看到一份完整 JSON 文档。`symbols` 以 `CONFIG_...` 为键，每项的 `effectiveValue` 对应当前求值结果；显式选择可在 `userValue` 查看。若其他选项要求启用该项，`reasons` 列出来源条件和 C# 声明位置。以 `sim:nsh` 为例，先将 `LIBDSP` 开启后关闭以显式保存关闭意图，再依次开启 `MOTOR`、`MOTOR_FOC`、`INDUSTRY_FOC`。保存后查看 `CONFIG_LIBDSP`，可以同时看到用户选择 `n`、有效值 `y` 和要求来源 `CONFIG_INDUSTRY_FOC`。重开存档后撤回 FOC，DSP 恢复关闭。

首次保存也会写出完整配置，无需先做修改。`config-header` 从同一配置生成 NuttX 的 `.config` 与头文件。H723 菜单显示只读架构与芯片符号、UART/DMA 软件需求、启动来源、引导位置和 DTB 导出开关，已选内核、apps 和模块的软件设置参与同一次求值与导出。`csconfig-workspace.json` 描述工作区，不能作为用户存档打开。旧版稀疏 JSON 存档和以 `# CSConfig 2` 开头的文本存档均无法用当前版本打开。

打开 `.csconfig` 时，编辑器从本机注册表查找文件所列 ID 和准确版本的内核、apps 和模块包，重建 Host 并比对配置定义。把文件从 A 复制到 B 后，在 B 打开并按 Ctrl+S 会保存到 B 中选定的文件。若缺包或定义不匹配，窗口显示原因，仍可搜索只读快照中的输入、有效值与规则来源。使用 `ProjectInit/project.py register <包根目录>` 登记对应版本的源码后，点击“重试自动恢复”。当前编辑器读取版本 4 的产品存档。

```powershell
.\CSConfig.Wpf.exe "D:\Product A\build\product.csconfig"
.\CSConfig.Wpf.exe --open-file "D:\Product A\build\debug.csconfig"
```

### Windows 双击打开

在发布目录运行以下命令。注册只作用于当前用户。右键任一 `.csconfig` 文件，在“打开方式”中选择 CSConfig，按需选择“始终使用”。若移动编辑器，请在新位置重新注册。

```powershell
.\FileAssociation.ps1 -EditorPath .\CSConfig.Wpf.exe
```

移除当前用户的 CSConfig 打开方式注册：

```powershell
.\FileAssociation.ps1 -Unregister
```

WPF 和 CLI 共用 `CSConfig.Runtime`。浏览范围由该工作区的板配置决定。通过项目初始化创建的工作区从 build 目录加载所选 kernel、apps 和依赖模块的描述程序集，编辑器首页显示实际源码路径。更改描述源码后重新执行该项目的 CMake configure。

- **浏览**。按原菜单层级展开，或切换“按源文件浏览”。搜索支持 `LIBDSP_PRECISION`、`CONFIG_LIBDSP_PRECISION`、英文提示和 C# 文件路径。默认只显示当前可见的项。勾选“显示全部（含不可用项）”可浏览依赖未满足的项和未接入文件中的只读声明。
- **对照**。选中配置项并展开“查看 C# 声明”可见实际 C# 路径、编译器记录的行号与源码，› 指向声明。手动切换到“迁移对照（可选）”后才读取独立映射与原 Kconfig。缺少对应原始行时，界面标明“无对应行”，仍可浏览原文件全文。
- **编辑**。例如搜索 `LIBDSP`，选中 Digital Signal Processing Library，将值设为 `y`。再选 `LIBDSP_PRECISION`，输入 `2`。输入有效时当即重新求值，焦点和插入位置保留。未满足的依赖和当前只读原因出现在值编辑器上方。
- **菜单**。选中普通菜单（如 `License Setup`）后，右侧显示该菜单的说明。展开左侧菜单再选中一个配置项，右侧出现该项的编辑器。源码位置可在“查看 C# 声明”中展开。
- **选择组**。`Build Host Platform` 在右侧下拉框显示 Linux、macOS、Windows 和 Other。选 Windows 后可在左侧展开 Windows Build Environment；换回 Linux 后该子菜单收起。搜索候选宏如 `CONFIG_ARCH_ARM64` 可定位到 CPU Architecture，展开源码可查看对应候选的声明。

### 在已注册项目中体验运行期配置

在 CLI 初始化的项目根目录执行下列命令。窗口打开本项目选择的内核、apps 和板配置；后续可直接重复第二条命令。

```powershell
cmake -S . -B build -G Ninja
cmake --build build --target menuconfig
```

以完整 NuttX、apps 和 `sim:nsh` 为例，搜索 `GET_UNIQUEID` 或 `AUDIOUTILS_LAME`，在右侧编辑并查看该字段的用户选择、有效值、活动和只读状态。对有要求来源的字段，面板会列出来源。左下方会话计数记录最近一次会话事务的求值和变化。

要观察真实关联规则，依次开启 `MOTOR`、`MOTOR_FOC`、`INDUSTRY_FOC`。再搜索 `LIBDSP`，可见库已启用，`LIBDSP_PRECISION` 可编辑。在库默认关闭且没有其他要求来源时，撤回 `INDUSTRY_FOC` 后，库恢复关闭。原生选择组会按当前候选项更新下拉框，切换具有子菜单的选项时目录随之更新。

按 Ctrl+S 保存，关闭并重新打开同一个 build 目录即可恢复。关闭窗口后可按需运行 `cmake --build build --target config-header` 生成配置头，或运行 `cmake --build build --target devicetree` 生成设备树产物（非工作区独立模式下也可使用窗口底部“导出”按钮导出头文件）。

### PC 验证

从 NuttX 根目录运行真实窗口检查。最后一个参数可选，用于保存窗口截图。

```powershell
dotnet run --project tools/CSConfig/Wpf/Tests/HostChecks.csproj -- ../Temp/csconfig-preview
```

实窗检查验证了 Build Setup 菜单、LibDSP 的 `Config<int>`、两种 UART 片段命名、Build Host Platform 的 `Choice<bool>`。选择 macOS 后该组只有 macOS 生效，导出包含 `#define CONFIG_HOST_MACOS 1` 与 `#define CONFIG_LIBDSP_PRECISION 2`。

手写示例默认计算 2 + 3 = 5。启用时输入 −1 会显示非负数约束的原因，模型保留 2 和 5。将第一项改为 7，第二项的计算默认值自动变为 8，结果为 15。第二项也可显式覆盖。切换为减法后结果为 −1，关闭计算后结果不可用。

真实窗口测试覆盖保持输入焦点时 `1 + 2 = 3`、暂时为空或只有负号、计算默认与显式覆盖、依赖分支即时切换、兼容选择文件的原生打开和另存对话框。

截图和本次日志在客户工程的 `Temp/csconfig-preview`，对应 `wpf-sidecar-menu.png`、`wpf-sidecar-edit.png`、`wpf-sidecar-choice.png`、`wpf-sidecar-computed.png`、`wpf-sidecar-live.png`、`wpf-sidecar-constraint.png`、`wpf-sidecar-restore.png`、`wpf-typed-check.log` 和 `wpf-standalone-check.log`。验证范围为 Windows Host，文件对话框由 UI 自动化操作，未编译固件或上板。

在新的 `sim:nsh` 工作区运行集成实窗检查。该检查会修改指定工作区并写入 .csconfig 和导出头文件，请指定专用的空白构建目录与截图目录。

```powershell
dotnet run --project tools/CSConfig/Wpf/Tests/HostChecks.csproj -- --runtime-workspace <build目录> <截图目录>
```

要复验普通菜单、主机选择和 CPU 架构选择的页面，可用以下命令打开已配置的 `sim:nsh` 工作区。检查会切换主机选项并还原，在截图目录留下选项下拉和候选源码定位记录，工作区选择文件保持原状。

```powershell
dotnet run --project tools/CSConfig/Wpf/Tests/HostChecks.csproj -- --menu-layout <build目录> <截图目录>
```
