# NuttX静态模块与typed驱动框架设计入口

> 客户工程当前只交付 UART。下文涉及的独立 W25Qxx 包、PC 样板和 hosted MTD 测试均已退出当前源码树，对应路径、命令和验证结果仅供回顾原阶段。

Contract version：1.0。**当前有限软件节点：手动 PC/Host 最小节点独立 PASS；Core+UART、Core+SPI、树外W25Qxx 的 Windows hosted C gate 独立 PASS；PC W25 Host R17 整条24命令 runner 真实 exit0。** C gate 证据为 W25 R5 72 TU/七进程及 N1 57 TU、N-SPI 64 TU 的 R6 新身份回归，最终独立整体review已APPROVE0（P0–P3全0），仅批准该有限hosted C节点。早期手动PC节点只到 STM32 HAL `pre-native candidate` C；新 R17 则以同代生成/检查（78份输出）、五个Host项目与demo file-app编译、ARM TargetAbi probe，验证demo单个W25Q32JV经SPI target→`W25Qxx.Add`的CLI与直接file-app Stage、canonical C/DTB/P7、defaults/三条claim/Catalog/source-map应用调用位置及原有限负例。R17 Stage后无CURRENT；本有限PC Host节点最终独立review已APPROVE0（P0–P3全0）。上述证据不覆盖ICS PCB/完整ICS Stage、P9、native adapter link、CMake/固件/真板、真实NuttX VFS、MCU栈与RAM、SPI IRQ/DMA/cache或NorBlock/FS。新Cortex-M7配置的同代TargetAbi probe、一次CLI Stage及原assert_stage均PASS；9文件同SHA短路径副本上的单份`diagnostics.c` ARM目标`-c` exit0，depfile确认新P6与ARMv7-M IRQ头，nm核`g_modules` 128 B，原atomic宏重定义warning留存。该有界复验未重跑R17的直接file-app Stage及有限负例，也不证明P9/固件/板。

**正式文档位置：`D:/Project/ICS_NUTTX_NATIVEAOT_CUSTOMER/nuttx/Documentation/design/typed-driver-framework/`。本目录为当前审阅版；两份旧中文标题文件仅保留导航，正式正文按下列入口阅读。**

先读[人读版与完整流程伪代码](01-usage-walkthrough.md)，再读[系统大纲](00-system-outline.md)：Kernel/Core、CPU架构、SoC、独立板厂商、driver、FS/net/services、Host工具和应用的关系。MCU使用公共C接口及静态链接，Host C#仅编译描述；“模块”不是运行下载插件。

**Board 目标是用户现有 ics-stm32h723zg，按现有设计输入选 STM32H723ZGT6。** ST 的 HAL reader、宏规则与芯片专属生成器归 `modules/soc/st/stm32/h7/host/tools`；`nuttx/tools` 仅保留芯片中立机制。Core/UART、SPI、W25的当前C PASS限Windows hosted软件链，R17 Host PASS限demo所选单器件Stage；N2 H723 HAL IRQ、完整产品Host/SDK、通用FS/socket桥和板级闭环仍按[交接入口](implementation/01-implementation-handoff.md)分别记录实施证据。其它芯片/历史驱动以后按需求迁移；H723/H743 可复用 H7 规则但各有精确事实，板厂商 ICS 不归 ST 芯片目录。

规范仍为36模块：7核心、2平台、25专业家族、Console/Shell服务及Host工具；[API索引](API-INDEX.md)定位公开类型/函数owner。模块包装不另造API权威，ports示例不等于支持所有芯片。

- [模块SDK、CMake树外包与H723边界](implementation/05-module-packages.md)：核心SDK目标、包发现/选择、隔离NuttX子构建与唯一ELF、board/driver接入及静态注册。
- [H723 USART1设备优先最小节点](implementation/06-h723-uart-device-node.md)：当前获授权的手写C配置、Core/UART与ICS板接入、唯一ARM应用ELF和目标验收边界；本页是实施合同，不表示已编译或上板。
- [B1-CATALOG合同导航](API-INDEX.md)：`module.json`、SourceKey/typed defaults、Host镜像/TargetAbi、compiled接口模板与每epoch切片的唯一owner入口；设计同步不表示实现完成。
- [实施交接](implementation/01-implementation-handoff.md)：当前范围、装配顺序与实施设计变更的讨论、专家决策、独立review流程。
- [验收矩阵](implementation/02-acceptance-matrix.md)：按实际选中模块报告设计、compile/link、Host及硬件状态，不把未执行写PASS。
- [通用桥与按需迁移](implementation/03-driver-consumer-migration.md)：FS/storage manager、typed_bind、卸载数据保护及SPI/I2C/MTD等迁移recipe。
- [源码参考索引](implementation/04-migration-inventory.md)：后续选包时定位旧源码，不是全历史迁移承诺。

普通file/socket FD保留，硬件操作通过统一Device/Session和typed API；选择树外模块不会恢复硬件read/write/ioctl。DMA/cache唯一由实际物理层负责，Host输入与canonical C/DTB同源。具体签名和生命周期始终以core/platform/family owner为准。

已验证的软件用法是：`os_device_open("/dev/w25q32", &open, &unknown)`取得通用设备，再以`os_unknown_query_mtd(unknown, &mtd)`取得MTD视图；`os_mtd_read(mtd, &read, deadline, &progress)`、`os_mtd_program(mtd, &program, deadline, &progress)`和`os_mtd_erase(mtd, &range, deadline, &progress)`执行读、编程和擦除。需要完成事件时用`os_mtd_submit_read(mtd, &read, &submit, on_complete, context, &request)`；按[Core请求生命周期](core/05-request-event-lifecycle.md)等待Terminal及callback排空、Release请求，再关闭/释放Session与视图。所有调用均检查`os_result`和MTD实际完成/未知量；本段是调用形状，精确ABI与所有权仍以[Core接口](core/02-device-namespace.md)和[MTD接口](drivers/mtd.md)为准。
