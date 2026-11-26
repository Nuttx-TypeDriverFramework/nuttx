# 强类型驱动框架与可执行设备树设计文档导航

本目录承载本平台“四大自研支柱 + 一个纯净上游锚点”架构体系的产品总纲、减法重构路线图及各子域接口规范。

---

## 1. 必读权威文档（Authoritative Specs）

所有跨仓开发、架构评审、新芯片/单板接入与代码重构，均按以下优先级执行：

1. **[产品与系统架构总纲（PRODUCT-ARCHITECTURE.md）](PRODUCT-ARCHITECTURE.md)** — **#1 权威产品与架构宪章**（v2，2026-11-27 改写）
   产品定位（单固件多硬件与预留驱动为第一功能）、最高工程准则、工程角色与目标体验、分层与依赖规则、核心设计准则、上游接缝、验收试金石。
2. **[v2 重构需求规格（v2-requirements.md）](v2-requirements.md)** — **规范性需求与实施依据**
   已确定的设计决策（DEC-1 至 DEC-17）、Host（单一 CSConfig 工具与单 `board.cs`）与固件侧规格、UART API、H7 适配要求、测试要求、允许修改范围、工作包 WP0–WP10 与完成定义。
3. **[NuttX 设备树与驱动开发约定（../../../AGENTS.md）](../../../AGENTS.md)** — **日常工程与审阅验收纪律**

背景材料：[设计与实现问题审阅报告（design-and-implementation-review.md）](design-and-implementation-review.md) — 现状源码问题诊断与 v2 设计推导。

> [!CAUTION]
> **规范效力与冲突裁决准则**
> 下方第 2 节的分专题文档以及 [architecture-review.md](architecture-review.md) **均为 v2 之前的历史文档，已被取代**，仅供查阅现状实现时参考。凡与上述三份权威文档冲突的内容（包括 BuiltIn 主模式、`.os_driver_reg` 字符串匹配、`os_unknown`/接口查询、`os_request`/`os_subscription`、Provider 魔数 ID、`HAL First` 表述等）一律无效。这些文档将在 WP10 中清理。

---

## 2. 分专题设计索引（Topic Index）

### 2.1 全局概览与公开接口速查

- [系统总体大纲](00-system-outline.md) — 内核、公共 CPU 架构、树外 SoC 包、单板包、应用与 Host 工具链的分层关系。
- [使用流程导览](01-usage-walkthrough.md) — 从硬件声明、代码生成到强类型设备调用的端到端流程参考。
- [公开 API 索引](API-INDEX.md) — `nuttx/include/nuttx/typed/` 下公开类型与函数所属模块速查。

### 2.2 支柱一：核心驱动框架与平台内存安全（Core & Platform）

- [C API 基础契约](core/01-c-api-contract.md) — 状态返回码、超时 `os_deadline` 与调用约定。
- [设备命名空间与会话模型](core/02-device-namespace.md) — `/dev` 路径发现、`os_unknown` 接口查询与会话引用管理。
- [BSP 与板级启动接口](core/03-bsp-porting.md) — 板级物理内存域上报与平台启动衔接。
- [运行态查询与诊断](core/04-runtime-compat-diagnostics.md) — 设备状态可观测性与故障诊断信息。
- [异步请求与事件订阅生命周期](core/05-request-event-lifecycle.md) — `os_request`、`os_subscription` 与同步排空关闭（Draining Close）语义。
- [资源依赖与单遍确定性启动](core/06-resource-startup-pm.md) — 编译期拓扑排序与驱动按序就绪机制。
- [全芯片共享基础设施 Provider](core/07-platform-resource-providers.md) — RCC、GPIO/Pinmux、NVIC、DMA 共享控制器的统一资源仲裁契约。
- [Bus Master、内存视图与 DMA 安全](platform/01-memory-master-dma.md) — 多总线域可达性、D-Cache 行对齐保护与显式受控 Bounce Pool。
- [设备树内置表与外部引导边界](platform/02-device-tree-dynamic-config.md) — BuiltIn `const` 描述符直通启动及未来 Bootloader 外部 DTB 交接边界。

### 2.3 支柱二与支柱四：可执行设备树与 CSConfig 工具链（Tooling）

- [Host 设备树编译管线](tooling/01-host-platform-config-compiler.md) — 多态 `DeviceNode[]` 物理规则校验与只读 C 描述符生成。
- [STM32 设备树建模与单板编写指南](tooling/02-stm32-device-tree-authoring.md) — 系列/子型号/封装三层能力叠加与极简 `board.cs` 声明。
- [设备树到 CSConfig 的单向推导](tooling/03-device-tree-to-csconfig.md) — 硬件事实如何输出带源码溯源的 `Require(CONFIG_*)` 软件约束。
- [CSConfig 上游同步与范围裁剪](../../../tools/CSConfig/Convert/README.md) — `convert.py --sync-upstream` 转换机制与 `product-scope.json` 软硬件边界规则。

### 2.4 外设族契约、服务与芯片端口（Drivers, Services & Ports）

- **当前主力纵向样板**：
  - [UART 强类型外设接口](drivers/uart.md) — 多实例串口收发、空闲分包、零拷贝接收租约与链路错误诊断。
  - [早期控制台与 Shell 服务](services/01-console-shell.md) — 启动早期轮询输出与正式串口控制台切换。
  - [STM32H7 时钟树绑定规范](ports/stm32h7-clock-binding.md) — PLL 分频计算、内核时钟源与波特率误差校验规则。
- **按需纵向扩展的外设族规范**（遵循“纵向做透一个外设族再启动下一个”原则）：
  - 总线与控制类：[SPI](drivers/spi.md) · [QSPI / OSPI](drivers/qspi-ospi.md) · [I2C](drivers/i2c.md) · [CAN](drivers/can.md) · [GPIO](drivers/gpio.md) · [Timer](drivers/timer.md) · [PWM](drivers/pwm.md) · [Watchdog](drivers/watchdog.md)
  - 存储与网络类：[MTD](drivers/mtd.md) · [Block](drivers/block.md) · [SDMMC](drivers/sdmmc.md) · [FMC Memory](drivers/fmc-memory.md) · [Ethernet](drivers/ethernet.md) · [USB Device](drivers/usb-device.md) · [USB Host](drivers/usb-host.md)
  - 模拟、传感与多媒体类：[ADC](drivers/adc.md) · [DAC](drivers/dac.md) · [RTC](drivers/rtc.md) · [CRC](drivers/crc.md) · [Entropy](drivers/entropy.md) · [Sensors](drivers/sensors.md) · [Audio](drivers/audio.md) · [Display](drivers/display.md) · [Camera](drivers/camera.md)

### 2.5 支柱三与上游锚点：树外包集成与工程实施（Implementation）

- [树外模块包与 CMake 构建集成](implementation/05-module-packages.md) — 芯片包与板包解耦组织、公开 SDK 边界与静态单 ELF 构建。
- [STM32H723 多串口设备节点实施](implementation/06-h723-uart-device-node.md) — ICS STM32H723ZGT6 产品样板的端到端接入与实测关注点。
- [VFS 命名空间桥与上层消费者衔接](implementation/03-driver-consumer-migration.md) — 保留 POSIX 文件/Socket FD 的同时隔离强类型硬件设备。
- [实施交接规范](implementation/01-implementation-handoff.md) · [验收矩阵](implementation/02-acceptance-matrix.md) · [历史源码参考索引](implementation/04-migration-inventory.md)
