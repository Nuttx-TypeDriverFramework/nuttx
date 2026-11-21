# 保存和恢复软件配置

WPF 的保存与打开、CLI 的 `--save-user` 与 `--load-user` 调用同一个 `ConvertedConfig` 实例接口。命令从 NuttX 源码根目录执行。

```powershell
dotnet run --project tools/CSConfig/ConvertedRuntime -- --compiled current.h edits.json --save-user product.json
dotnet run --project tools/CSConfig/ConvertedRuntime -- --compiled restored.h --load-user product.json
```

`edits.json` 是严格覆盖的名称和值字典，例如 `{"CONFIG_RR_INTERVAL":"10"}`。程序先加载指定基线，再恢复用户文件，最后应用显式命令行覆盖。可将 `--compiled` 换成 `--authoring-example` 运行计算示例。

用户文件只保存显式编辑。普通配置按稳定符号键记录原类型和值。枚举 Choice 每组保存一个选项键，例如 `"@choice/BOARD_MODE": {"value": "MODE_B", "type": "choice"}`。这里 `BOARD_MODE` 是组键，`MODE_B` 是选项声明关联的稳定符号键。匿名组和需要区分同名声明的组额外记录候选符号键，跨目录或版本迁移时，即使旧组键已失效，也可以凭仍存在的候选定位到唯一的组。载入时也接受旧版的布尔成员记录和扁平的 `{"CONFIG_MODE_B":"y"}` 文件。

- 配置移动到另一菜单后继续按原键恢复。已删除的符号、类型不匹配的值及在新依赖下无法生效的值各自给出提示；其余有效输入继续求值。
- 已选成员删除后，在当前组中使用合法默认或可选成员，并告知替代项。存在的 choice 没有可用候选时，加载失败并恢复加载前的编辑状态。
- 默认值和计算结果由当前版本重新求值。旧式平面字符串 JSON 也能通过 `--load-user` 导入。该旧格式缺少 choice 身份，因此对已经删除的键只能给出删项提示。
- 打开文件只读。保存时先写同目录的临时文件，再替换目标。需要保留旧版本时，将恢复后的结果另存新文件。
- 指定历史 `.config` 作基线时仍执行完整基线一致性检查。编辑配置的兼容恢复不会放宽该验证。

版本 1 的用户文件形如：

```json
{
  "formatVersion": 1,
  "selections": {
    "SUM_FIRST": { "value": "8", "type": "int" },
    "SUM_SUBTRACT": { "value": "y", "type": "bool", "choice": "ARITHMETIC_OPERATION" }
  }
}
```

## 作者规则如何影响已保存的选择

在菜单类的构造函数中可以用 C# 条件声明设置，也可以给另一个模块的布尔设置赋值。下面的 FOC 规则在用户编辑配置、重新打开用户文件时都会重新求值。

```csharp
internal sealed class MotorMenu : Menu
{
    static bool NeedsDsp() => Symbols.IndustryFoc.Value;

    internal MotorMenu()
    {
        if (NeedsDsp())
            Symbols.Libdsp.Value = true;
    }
}
```

规则要求启用 LibDSP 时，界面显示它的有效值及规则来源。关闭 FOC 后，仍然生效的其他规则继续起作用。所有要求都撤回后，LibDSP 恢复用户原先的选择或当前默认值。保存的用户文件只记录用户自己做的选择。

配置声明在打开模块时注册一次。请在 `if` 条件、条件体或条件调用的业务方法里读取 `Value`。若在构造函数开头单独写 `var active = Symbols.IndustryFoc.Value;`，此时尚未开始求值，打开模块会报错。需要共享判断时可采用上面的 `NeedsDsp()` 方法。
