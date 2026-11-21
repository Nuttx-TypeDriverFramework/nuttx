# C# 配置描述迁移索引

## 已迁移的声明

`LibDsp.cs` 对应 `libs/libdsp/Kconfig` 整个文件。顶层 `Kconfig` 在 `Library Routines` 菜单中无条件包含该文件。界面标题和帮助取自原文，包括 `LIBDSP_FOC_VABC` 的空帮助。

| 符号 | 类型 | 默认值 | 生效条件 |
| --- | --- | --- | --- |
| CONFIG_LIBDSP | bool，子菜单开关 | n | 总是 |
| CONFIG_LIBDSP_DEBUG | bool | n | LIBDSP=y |
| CONFIG_LIBDSP_PRECISION | int | 0 | LIBDSP=y |
| CONFIG_LIBDSP_FOC_VABC | bool | 隐含 n | LIBDSP=y |

原文件没有 `choice`。精度的帮助介绍 0、1、2，语法没有声明 `range`。因此输入 17 也应通过。当前 C# 整数接口使用有符号 64 位整数。在 LIBDSP=n 时，三个子项均从结果省略。C# 编辑器显式提交未激活子项的非关闭值会收到错误，原 Kconfig 求值器会忽略该输入。

完整应用树还有入向依赖。例如 `../apps/industry/foc/Kconfig` 中的 `INDUSTRY_FOC` 受 `MOTOR_FOC` 约束并 `select LIBDSP`。本描述覆盖文件自身的四个声明。完整板级配置仍需评估这种跨文件关系。

## 整树迁移路线

1. 从实际构建使用的根开始收集有序声明。模块构建通过 `cmake/nuttx_module_preconfig.cmake` 生成 `NUTTX_MODULE_KCONFIG_ROOT`，再由 `cmake/nuttx_kconfig.cmake` 调用 `olddefconfig`。使用同一次 configure 的 `BINDIR`、`APPSBINDIR`、`EXTERNALDIR`、`EXTERNAL_APPSDIR` 和同一份板级输入，才能覆盖生成的应用菜单和选定模块。磁盘上的文件清单只能估算规模。
2. 过渡期可以用现有 Kconfiglib 解析树提取界面元数据，并用构建系统的同一个求值器处理完整配置。保留现有根的其他符号和用户选择，只替换已迁移的声明或选择。将替换后的树整体求值，才能执行外部的 `select`、`imply` 和依赖。该过渡方案仍依赖原求值器。
3. 独立的 C# 后端需要保存每处定义的位置、包含顺序、菜单和 `if` 作用域、重复定义、带条件的 prompt/default/range、符号引用、反向依赖与 choice 成员。自动转换器遇到尚无映射的节点应报出文件、行号和语句并终止该次转换。缺少生成的必需输入时也要报告具体路径。
4. 每个迁移范围使用同一板级输入，对照现有 `olddefconfig` 的有效符号值、缺席项和最终 C 宏。多个 default 的优先级、跨文件 select/imply、choice 成员依赖、tristate 的 m 以及改变上游开关后重新求值都需要独立用例。板包、应用包和外部配置随构建变化，应分别记录已验证的输入组合。
