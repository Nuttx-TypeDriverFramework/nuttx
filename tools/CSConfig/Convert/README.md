# 同步产品 C# 配置

合并 NuttX 或 apps 上游源码后，在客户工程根目录执行：

```powershell
python -B nuttx/tools/CSConfig/Convert/convert.py --sync-upstream
```

产品范围在同目录的 `product-scope.json`。当前策略只排除已迁出 NuttX 内置树的 STM32H7 SoC、板目录和相应共享菜单项。产品自己的外置 SoC、板配置及其他芯片继续按已有配置工作。命令只读上游输入，更新同目录的 `CSConfig*.cs`、注册索引、外部符号名清单和可选来源映射。

| 操作 | 在上述命令末尾添加 |
|---|---|
| 先看模块的创建、更新、移除及菜单项目的裁剪 | `--dry-run` |
| 检查合并后是否需要同步，存在待更新输出时返回非零 | `--check` |

## 调整产品范围

- `exclude_paths` 是以工程根目录为基准的源路径 glob。用 `/` 分隔，`*` 匹配单层，`**` 匹配任意层。例如 `nuttx/arch/arm/src/stm32h7/**`。
- `exclude_symbols` 以共享源文件为键，列出要移出的准确符号名。例如 `nuttx/arch/arm/Kconfig` 中的 `ARCH_CHIP_STM32H7`。配置声明、choice 成员及其属性一起移出。
- 工具先解析配置，再投影到产品范围。它去掉指向排除目录的 include，并在指定的共享文件中处理被移出成员的 select、imply、默认成员、简单条件和专属依赖。新的复合条件同时涉及保留与排除项时，工具报告文件和源行，留待确认其业务含义。帮助文本、相似名称以及其他路径中的配置不按子串匹配。
- 上游删除的自动生成模块，只有内容仍与最近一次导入一致时才移除。手写原生模块会保留。已导入 C# 与上游源同时修改、上游移除一个本地改过的模块，或新源与已有手写模块占用同一路径时，命令报告 `CONFLICT`，本次同步不写盘。先对照两版保留业务改动，再重跑。仅 C# 一侧修改时，保留本地版本及其最近一次导入依据。

## 手写与构建

每个导入的模块以文件中首个继承 `Menu` 的类作为入口，每次打开配置时创建自己的实例。子菜单是独立的具名类，父菜单通过属性持有它，由 `Add(new 子菜单类型())` 按原声明顺序挂接。例如 `nuttx/net/CSConfig.cs` 中的 `NetworkMenu.Topologies` 持有 `NetworkTopologiesMenu`，可以通过它访问 `EnableStar` 和 `Role`。布尔、三态、整数、十六进制和字符串项通过实例的 `Config<T>` 属性访问。包含关系直接指向子模块的 C# 入口。条件、默认值、范围、帮助及选项之间的要求保留在模块源文件内。

`nuttx/arch/CSConfig.cs` 的 `Architecture` 是 `Choice<CpuArchitecture>` 属性。在 `choice.Option(CpuArchitecture.Arm, "ARCH_ARM", "ARM")` 一处定义 ARM 候选、跨模块使用的符号及显示文本。`choice.Default(CpuArchitecture.Arm)` 指定默认值，`Architecture.Is(CpuArchitecture.Arm)` 判断当前选择。枚举定义在拥有该组的菜单类内。新增候选时，在枚举与 `choice.Option(...)` 中分别添加成员和对应声明。普通布尔开关和单选候选分别用 `Config<bool>` 和 `Option` 表达。

单选组内部的附属整数等设置保留其原有类型。同一个符号在多个条件分支中的不同名称及帮助分别保留。上游引入可多选 m 的三态组或从外部文件动态载入候选时，导入器会标出源文件与行号，要求先处理其语义。

可从 `nuttx/boards/arm/mx8mp/verdin-mx8mp/CSConfig.cs` 查看板级开关，从 `apps/examples/hello/CSConfig.cs` 查看三态应用及其子项，从 `nuttx/libs/libdsp/CSConfig.cs` 查看布尔开关控制多个设置的例子。

在新目录编写 `CSConfig.cs`，构建时按物理文件路径注册。它可以独立存在。

```csharp
using CSConfig.Runtime;

namespace Product.Radio;

internal sealed class RadioMenu : Menu
{
    public Config<bool> StatusLed { get; }
    public Config<int> BlinkPeriod { get; private set; } = null!;

    internal RadioMenu()
    {
        StatusLed = this.Config<bool>("RADIO_STATUS_LED", "Enable status LED", false);
        if (StatusLed.Value)
        {
            BlinkPeriod = this.Config<int>("RADIO_BLINK_MS", "Blink period (ms)", 250);
        }
    }
}
```

声明依赖时，把配置项、菜单或 choice 放在普通 C# `if` 块内。需要在源项启用时强制另一个布尔项，可在同一依赖范围内写：

```csharp
if (Symbols.RadioStatusLed.Value)
{
    Symbols.BoardLeds.Value = true;
}
```

目标声明可以位于其他模块。三态源使用 `if (Symbols.Feature.Raw)` 保留模块档位，三态目标使用 `Symbols.Target.Value = Tristate.Yes`。目标由其他工作区提供时，导入器写出 `Symbols.Target.Raw = "y"`，可绑定该模块提供的实际类型。弱建议继续使用 `Imply`，允许用户显式关闭。手动修改过旧版生成文件的工程，可在保留本地修改的同时，按上述写法迁移旧的 `DependsOn` 和 `Select` 调用。重复声明的每个定义保留各自的条件作用域。

父目录使用 `this.Include<RadioMenu>()` 接入模块。索引按菜单类型注册，每个会话通过无参构造器创建菜单对象。全目录主机构建运行 `convert.py --index-only --build-dir <obj>`，从 C# 声明生成该次编译的 `<obj>/Symbols.g.cs` 和注册索引。注册工作区在自己的 `<build>/catalog/obj/Symbols.g.cs` 生成强类型符号，选中模块的声明提供实际类型。修改声明后重新执行构建（注册工作区重新执行 CMake configure）。单独运行 `--index-only` 只刷新源码注册索引。`SidecarSourceMap.json` 集中保存上游源对照数据，任一侧修改后不再使用过期行号。

转换自测使用 `python -B nuttx/tools/CSConfig/Convert/test_convert.py`。上游合并、重复同步和冲突回归使用 `python -B nuttx/tools/CSConfig/Convert/test_product_sync.py`，全部在临时目录运行。
