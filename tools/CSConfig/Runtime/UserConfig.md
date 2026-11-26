# 保存和恢复软件配置

从已注册的内核、apps、板和配置创建工程并运行 CMake configure 后，可在 WPF 新建并保存配置，或从命令行创建同一种产品文件。以下 PowerShell 命令从产品工程根目录执行，使用构建目录发布的 CLI。

```powershell
$cli = (Get-Content "./build/csconfig-host.txt" -Raw).Trim()
& $cli save-user --workspace ./build --output ./product.csconfig
& $cli open-user --user-config ./product.csconfig --export-header ./current.h
& $cli open-user --user-config ./product.csconfig --export-header ./updated.h --edits ./edits.json --save-user ./updated.csconfig
```

第一条 CLI 命令用板级默认值建档，也可附加 `--edits ./edits.json`。覆盖文件是名称和值的 JSON 字典，例如 H723 的 `{"CONFIG_EXPORT_DTB":"y"}`。最后一条命令先恢复原有用户输入，再应用新编辑，求值、导出并另存。

产品文件采用版本 4 JSON。`project.kernel`、`project.apps` 和 `project.modules` 中的包使用 ID 和准确版本。板选择记录在 `project.board` 的 module、name 和 config 字段中，可选功能记录提供包与名称。`project.definitionId` 用于核对所选配置定义和板级输入。`profile` 表示实际使用的配置模型。`symbols` 按 `CONFIG_名称` 排序，包含每项的用户值、有效值和来源。

迁移时复制一个 `.csconfig` 文件即可。在目标机安装 Python、CMake、Ninja 和 .NET SDK，并登记文件要求的源码包。打开时工具从本机注册表精确解析包 ID 和版本，在临时目录重建 Host 并核对配置定义。缺包或定义不一致时，WPF 显示原因，可搜索只读快照。补齐后可以重试。版本 3 及更早的产品文件不支持直接导入。

以下是某个符号的 JSON 记录。用户选过关闭，当前两个独立规则要求启用该符号。

```json
{
  "type": "bool",
  "effectiveValue": "y",
  "origin": "rule",
  "userValue": "n",
  "emitted": true,
  "reasons": [
    { "location": "motor/CSConfig.cs:18", "inputs": ["CONFIG_INDUSTRY_FOC"] },
    { "location": "audio/CSConfig.cs:27", "inputs": ["CONFIG_AUDIO_FILTER"] }
  ]
}
```

- `effectiveValue` 保存配置求值后的逻辑值，布尔量用 `y`、`n`，字符串采用普通 JSON 字符串。只有人工选过的项才有 `userValue`。恢复时只有用户输入参与赋值，工具会重新计算有效值和规则来源，并报告与上次快照的数值差异。
- `origin` 记录求值器选用的来源，例如声明默认值 `default`、隐式值 `implicit`、用户输入 `user`、板级基线 `baseline`、强制规则 `rule`、计算值 `computed` 或未激活 `inactive`。一个规则可能依赖多个符号，`reasons` 分别记录当前起作用的规则位置及实际读取的符号。无符号输入的无条件强制规则仅记录其位置。
- `emitted` 表示该有效值是否出现在当前 NuttX 导出中。没有生效的菜单项仍可保留其用户输入。`choiceGroup`、`choice` 及必要的旧候选键用于按稳定组恢复选项。
- 工具拒绝旧的稀疏 JSON、旧文本格式、损坏 JSON 及重复字段。打开文件只读；保存时先写同目录临时文件，再替换目标。
- 符号移动到其他菜单后按原键恢复。已删除、类型变更及依赖不再满足的用户设置分别给出提示。所选成员移除后，工具使用组内的合法默认项或其他可用项；没有合法成员时撤回此次加载。更新后的快照可另存，原件保持原样。
