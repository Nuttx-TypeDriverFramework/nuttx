# 用已注册的内核创建用户工程

Windows 上需要 Python 3.10 或更新版本、.NET 10 SDK、CMake 和 Ninja。注册和初始化由命令行 `project.py` 完成，WPF 打开已经 configure 的 build 目录。

## 六项约定

1. **内核与 apps 分别注册。** 各自用别名指向本机目录。已有 `tools/register-nuttx.py` 和 `tools/register-apps.py` 生成的 CMake 包别名可直接使用。内核、apps、板和 SoC 可以在不同磁盘。
2. **注册模块时指定内核。** 一次可以传入多个目录。工具递归扫描其中的 `module.json`，逐项登记板、SoC 和功能资源。只含板、只含 SoC、只含功能或混合存放均可，无需给模块仓库起别名。
3. **资源名称在所属内核内唯一。** 资源身份取自清单的 `kind` 和 `target`。重复登记同一资源路径会显示 `skip`。同一内核内同名同类资源指向不同路径时，工具报告冲突并撤回本次批量登记。另一内核可登记自己的同名实现。
4. **用户工程选四项。** `init` 在空目录中选择内核、apps、板和板配置。可以交互选择，也可以直接传入四个参数。项目文件保存别名、板的稳定标识和配置名。换机器后用相同别名登记本地源码，并新建 build 目录。
5. **按板自动解析依赖。** 工具按板清单的 `depends` 从所选内核的登记项中寻找依赖。版本或来源不符、缺少依赖时会报出对应资源。独立登记的可选功能只有进入所选板的依赖链才会加入当前模型。每个内核维护自己的集合，兼容性以具体包声明及实际验证为准。
6. **保存配置与生成分开执行。** configure 在 build 目录生成本机路径、板上下文和 PC 工具。`menuconfig` 打开该目录的编辑器，Ctrl+S 只写 `csconfig-user.json`。显式运行 `config-header` 才生成软件配置头。

## 注册和创建

以下 PowerShell 示例使用客户工程自带的 NuttX、apps、板和 SoC。可将每个路径换成独立的本机目录。在同一窗口运行。

```powershell
$sdk = 'D:/Project/ICS_NUTTX_NATIVEAOT_CUSTOMER'
$cli = "$sdk/nuttx/tools/CSConfig/ProjectInit/project.py"
python -B $cli register kernel customer_h7 "$sdk/nuttx"
python -B $cli register apps customer_apps "$sdk/apps"
python -B $cli register modules --kernel customer_h7 "$sdk/modules/boards" "$sdk/modules/soc"
python -B $cli list modules --kernel customer_h7

$product = "$env:TEMP/MyH723Product"
python -B $cli init $product --kernel customer_h7 --apps customer_apps --board ics-stm32h723zg --config typed-base
cmake -S $product -B "$product/build" -G Ninja
cmake --build "$product/build" --target menuconfig
```

交互方式运行 `python -B $cli init $product`，工具依次列出候选内核、apps、板和配置。目录必须为空或尚未创建。板也可直接填写清单中的稳定标识，例如 `--board NuttxModule::IcsH723Board`。选择内置 sim 时可使用 `--board sim --config nsh`。

工程根目录可纳入版本管理的初始化输出是 `CMakeLists.txt` 和 `csconfig-project.json`。再次运行 `cmake -S $product -B "$product/build" -G Ninja` 会重新解析已注册的本机路径。想查看实际使用了哪些模块和路径，打开 `build/csconfig-inputs.json`。

需要软件头文件时，运行 `cmake --build "$product/build" --target config-header`。H723 的 UART 软件菜单导出为 `build/include/csconfig/uart-config.h`，sim 完整配置导出为 `build/include/nuttx/config.h`。本工作流运行 PC 工具。

## 注册表

`python -B $cli list` 可查看当前注册表。Windows 默认将别名包和按内核划分的资源登记保存在 `%LOCALAPPDATA%/NuttX/cmake-packages`，别名同时供标准 CMake user package registry 使用。使用隔离环境时，先设置 `$env:CSCONFIG_REGISTRY_ROOT` 为一个绝对目录，再运行注册、初始化和 CMake configure。该变量设置期间会使用该目录中的注册表。
