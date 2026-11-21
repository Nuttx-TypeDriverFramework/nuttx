# C# 配置作者样板

直接打开 [CSConfig.AuthoringDemo.Wpf.exe](Wpf/bin/Release/net10.0-windows/CSConfig.AuthoringDemo.Wpf.exe)。默认打开「网络设置」。顶部菜单可以切换到「循环验证」「调试」「地区」和「通信」。调试配置写在普通 C# 类 [DebugMenu.cs](Examples/Region/DebugMenu.cs) 中。运行已构建的程序需要 .NET 10 Windows Desktop Runtime，文件须与同目录的依赖一起使用。

## 以对象编写网络拓扑菜单

在「更多演示 → 网络拓扑」打开，或使用以下命令直接运行。完整作者文件 [CSConfig.cs](Examples/NetworkTopology/CSConfig.cs) 使用普通 C# 属性组织 Network、Network Topologies、EnableStar 和 Role。属性名构成保存键，例如 `Network/Topologies/Role`。

```powershell
.\Wpf\bin\Release\net10.0-windows\CSConfig.AuthoringDemo.Wpf.exe --network-topology
```

1. 勾选 **Enable star topology**，**Node role** 出现，默认值是 Point。选择 Hub。
2. 取消勾选，角色隐藏且停止参与有效配置。点「保存 JSON」保存当前选择。
3. 关闭窗口，重新打开「网络拓扑」并载入 JSON。开关仍为关闭状态，再勾选后角色恢复为 Hub。

[对象适配层](Core/ObjectMenu.cs) 在窗口创建会话时沿公共配置属性挂接对象树。构造器设置的初始标志和事件订阅会交给共用的 `MenuSession`。菜单、配置与选择都实现同一个 `IItem` 接口。窗口编辑、有效配置导出及 JSON 载入沿用现有会话逻辑。此独立作者示例演示开关与角色联动；NuttX 的 L2、IPv6 前置条件以及 Hub 对 IP 转发的要求未接入本例。

从本目录运行 `dotnet run -c Release --file .\Checks\NetworkTopologyChecks.cs` 可复核角色状态、有效配置、存档恢复和菜单对象事件。

## 网络与服务

左栏用于编辑。右栏「字段状态」显示本页每个字段的用户选择、有效值和要求来源。隐藏项仍可在右栏核对其状态。「保存 JSON」保存用户的选择，供下次载入。「导出有效配置」写出此刻参与配置的值。两个文件分别命名，例如 `选择.json` 和 `有效配置.json`。

1. 网络默认关闭。勾选网络和高级设置，把超时改成 45。取消高级设置，超时编辑框消失，右侧仍可看到有效值 45。导出后检查 `network/timeout`。
2. 取消网络。现在超时未激活，打开高级设置仍可预设超时，导出的 JSON 中应找不到 `network/timeout`。再次勾选网络，应恢复先前的 45。
3. 再次关闭网络，再开启日志上传。此时网络的用户选择为关，有效值为开，网络开关变为只读，要求来源含日志上传。再开启远程诊断，应出现第二个来源。取消其中一个服务，网络仍然开启。
4. 保留最后一个服务并保存选择，重开窗口再载入。网络应仍然被要求开启。关闭最后一个服务，应恢复用户原先选择的关。
5. 切换到「循环验证」，勾选「测试循环要求」。窗口下方会显示导致循环的字段链，复选框回到编辑前的状态。可在操作前后分别导出，核对有效值一致。

作者用下面两行声明两个服务各自对网络的要求。高级开关的 `Changed` 只更新超时项的 `IsVisible`，网络开关的 `Changed` 更新其 `IsActive`。控制界面显示与控制导出可以分别设置。[网络与服务 C# 定义](Examples/Region/NetworkSettings.cs)

```csharp
network.RequireTrue(upload);
network.RequireTrue(diagnostics);
```

Windows 实窗已验证，未激活的超时可预设为 45，导出时省略，重新开启网络后恢复 45。[窗口验证记录](../../../../Temp/csconfig-authoring-demo/network-services/window-results.txt) · [双来源与隐藏超时实窗](../../../../Temp/csconfig-authoring-demo/network-services/01-two-sources.png) · [循环回滚实窗](../../../../Temp/csconfig-authoring-demo/network-services/03-cycle.png) · [模型验证记录](../../../../Temp/csconfig-authoring-demo/network-services/model-results.txt)

## 体验计算与平台联动

双击上方程序，在窗口顶部点「更多演示 → 计算与平台联动」，也可用参数 `--logic` 直接打开。两个输入默认为 1 和 2，右栏的 Item3 为 3。将 Item1 改为 5，Item3 即为 7。选择 STM32，默认模拟通道数 2，结果为 14。切到 PowerPC，参数换成模拟核数 4，结果为 28。平台参数仅用于演示。示例的公式和两个平台的声明均可在 [LogicSettings.cs](Examples/Logic/LogicSettings.cs) 中查看。

## 对比 100 项与 1,000 项的嵌套配置

在「更多演示」里分别打开两个嵌套窗口。两个窗口独立，可以并排做同一项修改。100 项包含 10 条采集线，1,000 项包含 100 条，每页完整展示一条线的 10 个活动字段。用「上一页」和「下一页」切换采集线。[嵌套模型定义](Examples/Scale/NestedSettings.cs)

1. 在两个窗口的第一页，沿「采集线 1 › 串口 › 定长 › 传输参数」把「每帧有效字节」从 8 改为 9。每批默认 4 帧，右栏的每批有效字节应从 32 变为 36。
2. 把「帧格式」从「定长」切到「分隔符」，观察这一层的输入、结果和默认值。再将上层的「通信方式」切到「网络」，内层选项会换成「数据包」和「字节流」。
3. 窗口底部显示该次操作的模型求值数量、模型耗时、控件写入／新建／移除数量及同步耗时。在嵌套窗口，将鼠标停在诊断文本上可查看更多路径。界面同步计时截止于控件属性更新，后续布局与绘制另计。

也可在本目录从命令行直接启动：

```powershell
.\Wpf\bin\Release\net10.0-windows\CSConfig.AuthoringDemo.Wpf.exe --nested 100
.\Wpf\bin\Release\net10.0-windows\CSConfig.AuthoringDemo.Wpf.exe --nested 1000
```

## 先试一个事件

1. 打开窗口，选择「调试」菜单。「开启调试」默认未勾选，「日志级别」隐藏。
2. 勾选「开启调试」，「日志级别」立即出现，初始值为 1。把它改成 3。
3. 取消勾选，日志级别立即隐藏。再次勾选，应恢复为 3。窗口底部列出每次变更写入、新建及移除的控件路径。
4. 在开启状态保存 JSON，关窗重开后载入。应恢复已勾选的开关和日志级别 3。

`DebugMenu` 用具名属性 `Enabled`、`Level` 持有两个配置项。构造函数先按开关当前值设置初始显隐，再订阅该开关的 `Changed` 事件。以后开关发生变化时，回调通过属性直接更新日志级别。

```csharp
Level.IsVisible = Enabled.Value;
Enabled.Changed += (_, _) => Level.IsVisible = Enabled.Value;
```

`Config<T>`、`Choice<T>` 和 `Menu` 都实现了 `IItem`。作者可以通过同样的事件语法订阅它们，也可以设置整个菜单的 `IsVisible`。[调试类完整定义](Examples/Region/DebugMenu.cs) · [IItem 接口](Core/Item.cs)

## 增加一个输入和计算项

把这两行放进地区菜单的定义，重新构建。左栏会出现可编辑的「端口数」，右栏会出现随输入变化的「总通道数」。

```csharp
var ports = region.Config<int>("ports", "端口数", 2);
region.Computed("channels", "总通道数", () => ports.Value * 4L);
```

要给选择项附带自己的配置，把下面几行放进同一菜单。选「单通道」会出现默认值为 1 的通道，选「双通道」会切到另一个默认值为 2 的通道。子菜单中还可以继续声明 `Choice`，与示例中的「串口 → 帧格式」写法相同。

```csharp
region.Choice<MenuContent>("board", "板型", [
    new("single", "单通道", new(m => m.Config<int>("channel", "通道", 1))),
    new("dual", "双通道", new(m => m.Config<int>("channel", "通道", 2)))
]);
```

国家和城市使用 `Choice<Country>`、`Choice<City>`。回调中的 `country.Value` 是 `Country` 枚举，`city.Value` 是 `City` 枚举。每次计算实际读取的字段决定了下次哪些修改会触发重算。[国家、城市及多层通信配置的完整写法](Examples/Region/CSConfig.cs)

在本目录运行以下命令构建并打开窗口。需要 Windows 和 .NET 10 SDK。

```powershell
dotnet run -c Release --project .\Wpf\CSConfig.AuthoringDemo.Wpf.csproj
```

## 验证联动和嵌套

1. 在「地区」选择中国、上海，再把国家改为日本。城市候选应变为东京和大阪，默认回退至东京，底部说明原选择已失效。选大阪，把每座城市的数量设为 7，总数量立即变为 14。
2. 在顶部打开「通信」，选择串口和固定长度。把帧长度设为 18。切到分隔符，将分隔字节设为 24。切回固定长度，应恢复 18。此时地区为日本，右栏的「地区调整后的参数」应为 20。
3. 把通信方式改为网络。网络通道的默认值为 2，串口和帧格式字段收起。把网络通道改为 43，点「保存 JSON」。
4. 关窗、重新启动，点「载入 JSON」。检查地区仍为日本、大阪、7，网络通道仍为 43。切回串口，分别检查固定长度 18 和分隔字节 24。

## 单独运行规模演示

同一窗口加 `--scale` 会额外加载 64 组、共 8,192 个字段。两种入口共用同一套会话、求值和界面代码。[规模数据定义](Examples/Scale/ScaleSettings.cs)

```powershell
.\Wpf\bin\Release\net10.0-windows\CSConfig.AuthoringDemo.Wpf.exe --scale
```

从源码运行时用 `dotnet run -c Release --project .\Wpf\CSConfig.AuthoringDemo.Wpf.csproj -- --scale`。打开「规模样本 1」，将输入值改为 7。每组有一个输入和 127 个计算项。检查当前页显示 15 个更新的结果，翻页后仍可看到其余结果。回到「地区」切换国家，底部的重算路径可用来核对哪些字段受到影响。模型与 WPF 控件同步分别计时，界面同步计时不含随后执行的布局和绘制。

在本目录运行独立检查，第一条命令复核配置项、选择项和菜单的事件，第二条复核强类型选中值、动态订阅、隐藏分支解绑和 8,192 个回调的实际执行次数。

```powershell
dotnet run -c Release --file .\Checks\ItemChangedChecks.cs
dotnet run -c Release --file .\Checks\ChoiceChecks.cs
```

Windows 实窗已验证默认隐藏、勾选显示、取消后开关控件保持原对象，以及把关闭状态和日志级别 23 一起保存后，在新进程载入并再次勾选恢复 23。[窗口记录](../../../../Temp/csconfig-authoring-demo/item-changed/window-results.txt) · [恢复后的截图](../../../../Temp/csconfig-authoring-demo/item-changed/03-restored.png) · [18 组事件检查](../../../../Temp/csconfig-authoring-demo/item-changed/events.txt)

上一个只含地区与通信的版本已验证新窗口载入旧 JSON，以及规模模式的局部更新。[旧版模型记录](../../../../Temp/csconfig-authoring-demo/simplified/model-results.txt) · [旧版实窗记录](../../../../Temp/csconfig-authoring-demo/simplified/window-results.txt)
