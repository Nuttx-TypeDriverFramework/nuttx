# 设备树、CSConfig 与 STM32H7 强类型驱动适配架构审阅报告

> [!CAUTION]
> **本文已归档（历史文档），不再具有规范效力。** 自 2026-11-27 起由 [v2 重构需求规格](v2-requirements.md) 与新版 [产品与系统架构总纲](PRODUCT-ARCHITECTURE.md) 取代，最新问题诊断见 [设计与实现问题审阅报告](design-and-implementation-review.md)。本文中以 BuiltIn 为主模式、`.os_driver_reg` 字符串匹配、`os_unknown` 会话模型、异步请求与事件订阅等结论均已废止，请勿据此实施。本文将在 WP10 中清理。

> **审阅维度**：架构层面的正交性、简约性、职责边界与演进舒适度（非代码细节挑刺）
> **审阅范围**：Host 设备树与平台编译链（`nuttx/tools/`）、软件配置系统（`nuttx/tools/CSConfig/`）、公共强类型驱动框架（`nuttx/include/nuttx/typed/`、`nuttx/drivers/typed/`）、ST 芯片包（`modules/ST/`）与 ICS 板包（`modules/ICS/`）

---

## 1. 总体结论

| 评估维度 | 评分 | 核心判断 |
|---|---|---|
| **顶层设计理念（Vision）** | **8.5 / 10** | 方向非常现代且切中嵌入式痛点：用强类型可执行 C# 替代 DTS 文本、用模块就近的 `CSConfig.cs` 替代 Kconfig、将 SoC 包与板包彻底解耦出内核树、显式建模 DMA/Cache/SRAM 可达性，整体认知模型优于传统 NuttX 宏拼装与 DTS+YAML 宏魔术。 |
| **落地架构优雅度（Execution）** | **5.5 / 10** | 存在明显的“多轮严苛验收驱动下的防御式堆砌与叠床架屋”：仅交付双路 UART 样板，却并存了**两套互不打通的设备树编译管线**、**三代重叠的 CSConfig 运行时**、**~1.3 MB 的内核框架 C 代码**与 **1.54 MB 的 JSON Schema**，且关键扩展点写死了 `UART` 与 `H723`。严谨有余，从容与简约不足。 |

一句话概括：**灵魂是对的，但盔甲太重且穿了两层。在横向扩展下一个外设（SPI / CAN / ETH）或下一颗芯片（STM32H743）之前，必须先做一次激进的架构减法与管线合一。**

> [!IMPORTANT]
> **最高改造准则：零兼容性包袱，优先直接删除（Zero Compatibility, Delete First）与最小化侵入上游内核**
>
> 本工程处于架构塑形期，**后续所有重构与演进均不考虑任何向后兼容，同时严格守住上游内核边界**：
> - **不兼容旧工具链与中间格式**：废弃的编译器、Schema、`hardware-facts.json`、过渡目录直接删除，不保留双轨分支、兼容投影或 Adapter 包装；
> - **不兼容构建期旧 Kconfig 求值桥与旧存档**：直接删除构建期 Kconfiglib `olddefconfig` 影子求值桥、`board-baseline.cmake`、`hardware_facts_to_kconfig.py`、Kconfig `merge` 回写及早期 CSConfig 运行时层（`Model` / `AuthoringDemo` / `Staging`），不需要兼容旧版 `.csconfig` 存档升级迁移；
> - **不保留静态单 ELF 内伪跨进程二进制 ABI 防御**：固件是源码级单次编译静态链接，直接删除所有 `os_abi_header`（`abi_size` / `abi_major` / `abi_minor`）版本号仪式；
> - **不为假想需求保留重型机制**：凡当前真实产品不需要的能力（如运行中热切换设备树 Epoch、未验证的空壳外设目录），一律先删后建，绝不允许用“加一层兼容胶水”替代“删除错误抽象”；
> - **最小化侵入上游内核（Upstream NuttX Core Non-Intrusiveness）**：重构范围严格限定在 **(a)** 强类型驱动框架（`nuttx/drivers/typed/`、`nuttx/include/nuttx/typed/`）、**(b)** Host 设备树、ModuleSdk 与 CSConfig 工具链（`nuttx/tools/`、`nuttx/cmake/nuttx_module_*.cmake`），以及 **(c)** 树外 SoC/板包与顶层入口（`modules/`、根 `CMakeLists.txt`）。上游 Apache NuttX 的其余子系统（如 `sched/`、`fs/`、`mm/`、`net/`、`libs/` 及 `arch/arm/src/armv7-m/`、`arch/powerpc/` 等公共 CPU 架构代码）**必须最大限度保持上游原貌**以维持低冲突合并；同时**完整保留 `nuttx/` 与 `apps/` 下的上游 `Kconfig` 文件及 `nuttx/tools/CSConfig/Convert/convert.py --sync-upstream`**，专供拉取上游更新时自动转换为旁路 `CSConfig.cs`。

---

## 2. 值得保留的四大架构亮点

在收敛重构时，以下四个核心设计应当作为“不动产”完整保留：

1. **极佳的板级 C# 声明体验**
   板级入口 [`modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs`](../../../../modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs) 仅约 50 行，通过 `STM32H723ZGT6.Chip` 直接以强类型属性引用 `chip.USART1`、`chip.PA9`、`chip.DMA1.Stream0`，无魔法数字、无寄存器地址，并在 Host 侧一次性拦截未引出引脚、PLL VCO 超限、波特率分频误差 > 2% 与 DMA Stream 争用。
2. **芯片包“系列 → 子型号 → 封装料号”三层叠加与官方数据源绑定**
   [`STM32H7.cs`](../../../../modules/ST/soc/stm32/h7/devicetree/STM32H7/STM32H7.cs) → [`STM32H723.cs`](../../../../modules/ST/soc/stm32/h7/devicetree/STM32H7/STM32H723/STM32H723.cs) → [`STM32H723ZGT6.cs`](../../../../modules/ST/soc/stm32/h7/devicetree/STM32H7/STM32H723/STM32H723ZGT6.cs) 层次清晰；封装引脚直接解析 ST 官方 `STM32_open_pin_data` XML（带 SHA-256 锁定），HAL 初始化枚举由 [`Stm32HalInitGenerator.cs`](../../../../modules/ST/soc/stm32/h7/host/tools/Stm32HalInitGenerator.cs) 从真实 CMSIS/HAL 头抽取生成 `GeneratedHal.g.cs`，杜绝了人工抄手册引入的错误。
3. **硬件事实到软件配置的单向推导与溯源**
   芯片包（`modules/ST`）、板卡包（`modules/ICS`）与内核仓物理隔离；板级选择 `UartTransport.Dma` 后单向推导 `Require(CONFIG_OS_DMA)` 并附带板文件字段来源说明，撤回硬件需求后自动恢复原软件默认值，消除了传统 Kconfig 手工双配不一致的问题。
4. **把 STM32H7 最痛的 DMA / Cache / 内存域安全显式化**
   显式建模 Bus Master、平坦物理内存窗口（`os_memory_window`）、Cache Line 对齐与 Bounce Pool（[`stm32h7_memory.c`](../../../../modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_memory.c)、[`dma.c`](../../../drivers/typed/platform/dma.c)），资源不满足明确报错而非静默退化为轮询。

---

## 3. 五大结构性架构问题（历史诊断归档）

### 问题一：Host 设备树编译链“双轨分裂”，且中间契约违反开闭原则

重构前工作区同时存在两套完全平行的平台配置管线（见 [`NuttxSDKModules.cmake`](../../../tools/ModuleSdk/NuttxSDKModules.cmake) 早期 `MANUAL_CONFIG` vs `PLATFORM/PROFILE` 分支）：

```mermaid
flowchart TB
  subgraph PipeA["管线 A：重型通用编译器（约 1MB C# + 1.54MB Schema，当前 H723 未接入）"]
    A1["abi.schema.json (1.54 MB)"] --> A2["PlatformConfigSchema + PlatformConfigSdk"]
    A2 --> A3["platform-config 编译器"]
  end

  subgraph PipeB["管线 B：H723 实际运行的捷径管线（写死 UART + 半手写配额）"]
    B1["ICS board.cs"] --> B2["HardwareDeclaration.cs（顶层写死 UartSelection[]）"]
    B2 --> B3["ICS 板包 host/（FrozenHardware + H723BoardHeader）"]
    B3 --> B4["H723GraphEmitter + H723Platform.c.in 字符串模板"]
    B3 --> B5["半手写 typed_uart_manual/product_profile.h"]
  end
```

具体架构症结：

1. **两套编译器并存造成维护分裂**：仓库背负着 `PlatformConfigSchema` / `PlatformConfigSdk` / `platform-config` 近百万字节代码的复杂度，而真实交付的 H723 固件在根 [`CMakeLists.txt`](../../../../CMakeLists.txt) 早期走的却是 `MANUAL_CONFIG` + 模板替换。
2. **公共中间层写死了具体外设（违反开闭原则）**：早期公共目录的 `tools/HardwareDeclaration/HardwareDeclaration.cs` 在顶层直接定义了 `UartSelection[] Uarts`，而非通用的 `IDeviceNode[]` + 外设族扩展载荷。每新增 SPI、I2C、FDCAN 或 ETH，都必须联动修改内核公共契约、`tools/CSConfig/Staging/StagingProfile.cs`、导出器与 C 模板，无法做到外设模块正交插拔。
3. **板包承担了本属于框架/SoC 的生成重活**：早期 `modules/ICS/boards/ics-stm32h723zg/host/` 下有二十多 KB 的生成逻辑（`FrozenHardware.cs`、`H723BoardHeader.cs`、`BoardDeviceTreeHost.cs`），在板包内手写 `0x00723111u` 等 Magic Resource ID、拼装 `NormalBootAction` 序列、汇总 `DT_ICS_H723_UART_TOTAL_*` 宏以喂给手写的 `typed_uart_manual/generated/typed/product_profile.h`。换第二块同芯片单板时，无法只写一份 50 行的 `board.cs`，还得复制或改造一整套板级 Host 生成代码。

---

### 问题二：CSConfig 内部“三代同堂”、Roslyn 重写黑魔法过重，且未真正脱离 Kconfig

模块侧的 `CSConfig.cs` 语法本身可读性很好（如 [`libs/libdsp/CSConfig.cs`](../../../libs/libdsp/CSConfig.cs)、[`sched/CSConfig.cs`](../../../sched/CSConfig.cs)），但早期工具链有明显历史包袱：

1. **三代模型与错位命名空间叠在一起**：
   - 第一代：`tools/CSConfig/Model/ConfigSchema.cs` + `Descriptions/` + `Staging/`（平铺式 Schema）；
   - 第二代：`tools/CSConfig/Runtime/Menu.cs`（早期命名空间仍叫 `namespace CSConfig.AuthoringDemo`）；
   - 第三代：`tools/CSConfig/ConvertedRuntime/Authoring.cs`（内部通过强转桥接第二代会话）。
2. **为隐式 `if (X.Value)` 引入了整套编译期 AST 重写链**：
   为了让作者在构造函数里直接写 `if (Libdsp.Value)` 仍能注册未激活分支，工具链引入了 [`AuthorCompiler/BranchBinder.cs`](../../../tools/CSConfig/AuthorCompiler/BranchBinder.cs)，早期每次配置需要先调 Python 扫描索引生成符号，再用 Roslyn 编译并重写全仓 `CSConfig.cs` 的语法树（见 [`workspace.cmake`](../../../tools/CSConfig/workspace.cmake)）。
3. **硬件基线仍在幕后调用旧 Kconfig 求值**：
   在早期 `tools/CSConfig/board-baseline.cmake` 与 `hardware_facts_to_kconfig.py` 中，配置流程仍需构造临时 dummy `Kconfig` 树并运行 Python Kconfiglib `olddefconfig` 生成 `kernel-baseline.config`，再导入 `BoardProfiles.cs`。上游 `Kconfig` 原本仅应作为 `Convert/convert.py --sync-upstream` 的离线同步源保留，而早期构建期求值仍依赖 Python Kconfiglib 影子桥接。

---

### 问题三：STM32H7 适配层混淆了“H7 系列”与“H723 型号”，且 Provider 粒度反直觉

ST 芯片包的启动（[`stm32h7_start.c`](../../../../modules/ST/soc/stm32/h7/native/chip/stm32h7_start.c)）与时钟切换（[`stm32h723_clock.c`](../../../../modules/ST/soc/stm32/h7/native/chip/stm32h723/stm32h723_clock.c)）严格遵循了 RM0468 硬件规范，但早期模块结构存在三处失衡：

1. **名义上是 `Stm32H7Soc`，实现上到处写死 `H723`**：
   - [`native/chip/CMakeLists.txt`](../../../../modules/ST/soc/stm32/h7/native/chip/CMakeLists.txt) 早期直接硬编码 `COMPILE_DEFINITIONS "STM32H723xx"`；
   - 早期 `stm32h7_uart_typed.c` 首部即 `#if !defined(STM32H723xx) #error`，内部直接绑定 `stm32h723_uart_*` 与 `struct stm32h723_serial_config`；
   - [`stm32h7_start.c`](../../../../modules/ST/soc/stm32/h7/native/chip/stm32h7_start.c) 早期直接 `#include <generated/typed/stm32h723_cpu.h>` 并调用 `stm32h723_supply_initialize`。
   - 扩展 `STM32H743` / `STM32H750`（同款 USART IP，仅时钟树频点与域划分不同）时，无法仅通过新增子型号数据表完成适配。
2. **Provider 粒度扭曲了真实硅片拓扑**：
   在早期 `H723Platform.c.in` 与 `stm32h723_uart_providers.c` 中，每启用一路 UART 就虚拟出一个 `/dev/provider/usartX` 节点，为该串口单独注册一套私有的 Clock / Pin / IRQ Provider（约 500 行样板代码，甚至在 `pin_apply` 中夹带了 UART 外设复位）。
   在真实硬件中，**RCC、GPIO/Pinmux、NVIC、DMAMUX/DMA 是全芯片唯一的共享基础设施控制器**，UART、SPI、I2C 都是它们的消费者。
3. **引脚 AF 复用表仍是手工维护**：
   封装引出脚已实现从 ST XML 自动读取，但早期 `H723UartRoute.cs` 中的 `AlternateFunction` 依然是手写 `switch` 分支。后续扩展全芯片 SPI / I2C / TIM / CAN 时，手写 AF 映射表极易遗漏或出错，应直接从 ST `GPIO-*_Modes.xml` 自动导入。

---

### 问题四：公共强类型驱动框架与 C API 仪式感过重，体量与功能失衡

1. **框架体量远超 MCU 驱动层应有的轻量边界**：
   早期 `nuttx/drivers/typed/` 下的 C 源码曾达 **~1.3 MB**（其中 `registry_epoch.c` 149 KB、`config_snapshot.c` 112 KB、`resource_graph.c` 91 KB、`device_registry.c` 88 KB），单个产品配置头 `typed_uart_manual/generated/typed/product_profile.h` 需要对齐 **90+ 个 `OS_CFG_*` 容量宏**，单个 UART 节点需携带 14 项配额参数。
2. **单 ELF 内部引入了重度 COM / Binder 风格的调用样板**：
   从早期应用样板 `typed_uart_manual/ics_app_main.c` 可以看到：在同一个静态链接的 MCU 固件内，每次调用都需手工填充 `abi.abi_size` 与 `abi.abi_major`；打开串口要经历 `os_device_open` → `os_unknown_query_interface` → `os_interface_ref_release` → `os_unknown_query_uart`；关闭一个端口要在应用层手写两个 `for (;;)` 循环轮询 `OS_BUSY` / `OS_TIMEOUT` 依次排空并释放订阅、视图与设备句柄。
3. **编译期静态事实在多处重复校验了四遍**：
   同一组引脚合法性、波特率误差、IRQ 优先级范围，在 `board.cs` Host 校验一遍、`HardwareDeclaration.Validate()` 校验第二遍、MCU 上电 `stm32h723_uart_hw.c` 校验第三遍、`stm32h723_uart_providers.c` 寄存器回读比对第四遍。在 BuiltIn 静态表模式下，过度防御让 UART 适配层膨胀到近 2,800 行 C 代码（仅 `stm32h7_uart_typed.c` 即达 1,982 行 / 60 KB），掩盖了核心收发状态机。

---

### 问题五：树外模块包穿透引用了内核私有 `internal.h`，SDK 边界破窗

架构规范要求树外 SoC 包与板包仅依赖版本化的公开头文件 `nuttx/include/nuttx/typed/**`，但早期实现穿透了这一边界：

- [`modules/ST/soc/stm32/h7/native/chip/CMakeLists.txt`](../../../../modules/ST/soc/stm32/h7/native/chip/CMakeLists.txt) 早期显式将 `${NUTTX_DIR}/drivers/typed/config` 与 `${NUTTX_DIR}/drivers/typed/platform` 加入私有头文件搜索路径；
- 早期 `stm32h7_uart_typed.c`、`stm32h723_uart_providers.c` 以及板包 `ics_h723_boot_ops.c` 直接 `#include` 了 `"drivers/typed/core/internal.h"`、`"drivers/typed/config/internal.h"`、`"drivers/typed/platform/resource_internal.h"` 与 `"drivers/typed/uart/private.h"`。

这说明公开的 `include/nuttx/typed/backend/*.h` 尚未形成自洽闭环，内核内部数据结构一旦重构就会直接打断树外芯片包与板包的编译。

---

## 4. 零兼容前提下的“直接删除清单”（Delete-First Inventory）

一旦确立**“不考虑任何向后兼容”**，仓库里有一大批代码和机制其实是前序迭代为了“兼容旧阶段 / 防御跨进程二进制漂移 / 预留假想热切换”而造出来的历史包袱，重构时应**直接删除而非修补或封装**：

| 建议直接删除的目标 | 所在路径 / 机制 | 为什么可以直接删（零兼容视角） |
|---|---|---|
| **1. 重型 JSON Schema 与元编程编译器整套目录** | `nuttx/tools/PlatformConfigSchema/`（含 1.54 MB `abi.schema.json`）、`PlatformConfigSdk/`、`platform-config/`、`ModuleSdk/targetabi/`、`modules/ST/.../schema/` | 静态单 ELF 固件根本不需要用百万字节 JSON Schema 去生成 C 结构体再跑交叉编译 ABI 探针；直接用几千行干净的 C# 强类型模型直出 C `const` 表，手写几十行清晰的公开 C 头文件即可。 |
| **2. 所有 C 结构体的 `os_abi_header` 版本握手** | `include/nuttx/typed/*.h` 中的 `abi_size`、`abi_major`、`abi_minor` 及全仓所有 `sizeof(*out)` 检查 | 整个固件是一次源码编译静态链接进同一个 ELF 的，不存在“旧版二进制驱动 DLL 动态加载到新版内核”的场景。删掉它能瞬间砍掉大量样板代码与心智噪音。 |
| **3. 运行时多代 Epoch 热切换与快照事务引擎** | `drivers/typed/config/`、`drivers/typed/core/registry_epoch.c`（149 KB）中的双代/三代热切换状态机 | MCU 单板接线在 PCB 上是固定的（即便未来支持 Bootloader 传 DTB，也只需上电单次解析建表，无需运行中边跑 DMA 边热换设备树）。删掉运行时热切换可让 `drivers/typed/` 从 1.3 MB 瘦身一个数量级。 |
| **4. 板包内的 Host 生成器与手写过渡配置** | `modules/ICS/.../host/`、`modules/ICS/.../native/typed_uart_manual/`、`hardware-facts.json`、单口兼容分支 | 这些全是过渡期的临时拐杖。图展开与容量求和应归入通用层，板包只保留纯粹的 `board.cs`、链接脚本与板级钩子。 |
| **5. CSConfig 早期世代与构建期 Kconfig 求值/合并桥** | `CSConfig/Model/`、`Descriptions/`、`AuthoringDemo/`、`Publishing/`（`merge` 回旧 `.config`）、`Staging/`、`board-baseline.cmake`、`hardware_facts_to_kconfig.py` 及 `olddefconfig` 影子求值步骤 | 构建期不再调用 Kconfiglib `olddefconfig`、不再 `merge` 局部菜单回旧 `.config`、不再兼容旧版 `.csconfig` 存档，只保留唯一一套纯 C# 配置运行时与单一种存档格式。**注意完整保留**上游 `nuttx/` 与 `apps/` 下的 `Kconfig` 文件及 `tools/CSConfig/Convert/convert.py`（`--sync-upstream`），专供上游拉取后的离线转换同步。 |
| **6. 尚未纵向跑通真实硬件的半成品外设桩目录** | `drivers/typed/` 下除当前已实装验收外设外的二十余个占位/仅协议片段目录 | 遵循“做一个外设族就从 Host → SoC → 框架 → 板测纵向做透一个”的原则，未实装的半成品目录先删净或移出主干，避免空壳 API 反向绑架核心框架重构。 |

---

## 5. 迈向“舒适与优美”的四步重构路线图

在零兼容包袱且最小化侵入上游内核的前提下，建议按以下四个切口干脆利落地完成架构瘦身（保留现有 `board.cs`、`CSConfig.cs` 作者体验以及上游 `Kconfig` + `Convert/convert.py` 离线同步链，其余历史包袱一律推平）：

| 阶段 | 重构目标 | 核心动作（直接删改，不留兼容层） | 架构试金石（验收标准） |
|---|---|---|---|
| **Phase 1：砍掉双轨编译器与板包胶水** | 建立唯一、极简的设备树直通管线 | 1. 直接删除 `PlatformConfigSchema` / `PlatformConfigSdk` / `platform-config` / `targetabi` 与 `hardware-facts.json`；<br>2. 将轻量设备树管线升级为唯一主干，把 ID 分配、启动序列、容量汇总全部收归通用 Host 层，直接删除 `typed_uart_manual/` 与 `modules/ICS/.../host/`。 | 新增第二块 H723 单板时，**板包只需编写 50 行 `board.cs` + `.ld` 链接脚本**，零 C# 生成器代码、零手写配额头文件。 |
| **Phase 2：节点模型插件化与 SoC Provider 归位** | 打开外设与同系芯片的正交扩展能力 | 1. 删除中间声明里写死的 `UartSelection[]` 及跨进程 JSON 序列化桥（`hardware-declaration.json` / 中央 `[JsonDerivedType]`），将设备树内聚为 `CSConfig` 进程内 Stage 1，外设节点直接在内存对象上实现纯 C# `IDeviceNode` / `IStm32H7DeviceNode`；<br>2. 删除每路串口私有的 `stm32h723_uart_providers.c`，在 `modules/ST` 建立全芯片唯一的共享 RCC / GPIO / NVIC / DMA Provider，并从 ST GPIO XML 自动读取全芯片 AF；<br>3. 拆清 `stm32h7` 系列共用 C 驱动与 `h723` 子型号纯数据表。 | 1. 新增 SPI 驱动时**零修改内核公共工具与 GPIO/DMA Provider**；<br>2. 新增 `STM32H743` 料号时直接复用 `stm32h7_uart.c`。 |
| **Phase 3：内核框架大瘦身与 C API 去仪式化** | 让驱动框架回归嵌入式应有的锋利与清爽 | 1. 删除 `os_abi_header` 版本握手、删除运行时多代 Epoch 热切换事务、清理未实装外设空壳目录；<br>2. 收敛为 **9 份精炼公开 SDK 头文件**（`types.h`、`init.h`、`dma.h`、`provider.h`、`platform.h`、`device.h`、`request.h`、`uart.h`、`backend/uart.h`）与 **11 个正交内核 C 单元**，由 `nuttx_module_native.cmake` 物理隔离内核私有头；<br>3. 用平坦物理窗口 `os_memory_window`（`stm32h7_memory.c` 68 行）取代 4 层间接引用链与链接脚本私有符号污染；<br>4. 将 `close` 排空收拢进框架内部，删除 MCU 端对编译期静态常量的四重重复校验。 | 1. `drivers/typed/` 核心代码精简至 11 个 `.c` 文件；<br>2. `modules/ST` 与 `modules/ICS` 100% 隔离内核私有头并在 `-Wall -Werror` 下零警告编译；<br>3. `ics-stm32h723zg:typed-dma` 实测固件 Flash 直降 **56,940 B**（`409,488 B -> 352,548 B`），静态 SRAM 直降 **17,060 B**（`64,176 B -> 47,116 B`）。 |
| **Phase 4：CSConfig 单一运行时、正交四命令流水线与 3 文件导出收敛** | 完成构建期纯 C# 配置闭环、`<build>/tools` 物理自包含与保留上游同步转换 | 1. 直接删除 `Model`、`AuthoringDemo`、`Staging`、`Publishing(merge)` 等历史运行时层；BuiltIn 模式设备树导出从 9 份文件彻底收敛为 **3 份高内聚文件**（芯片中立 `product_profile.h`、合并芯片头 `stm32h7_config.h`、多态纯 `const` 平台表 `platform_description.c`），删除 4 份未参与编译的反射 C 文件（`bootstrap.h/c`、`board.h/c`）与 8 项僵尸 SDK/CMake 字段；<br>2. 彻底废除用户目录隐藏缓存（`AppData` 缓存），将宿主二进制、in-tree CMake 包与 Roslyn 动态编译缓存 100% 收敛至 `<build>/tools/{csconfig,packages,cache}`（删除 `<build>` 即零残留）；<br>3. 全量采用 .NET 10 SDK 内置 `System.CommandLine` 规范化子命令，落地正交四命令契约（`cmake -S` 轻量初始化、`menuconfig` 纯意图编辑与 Dirty Gate、`devicetree` 独立生成 3 份 C/头或 `stm32h7_config.h + board.dtb`、`config-header` 独立生成 `config.h`、`cmake --build` 经 `sync-build` 按字节级 Write-If-Changed 自动同步并增量构建固件）；<br>4. 由芯片/板 C# 直接输出客观物理身份与 `*_HAVE_*` 能力存在性，删除构建期 Kconfiglib `olddefconfig` 影子桥，同时**完整保留**上游 `nuttx/` 与 `apps/` 下的 `Kconfig` 文件及 `tools/CSConfig/Convert/convert.py`（`--sync-upstream`）。 | 1. 构建期零调用 Python `kconfiglib` / `olddefconfig`、零求值 `Kconfig`、零 `AppData` 缓存污染、零 `.dts` 文本输出；<br>2. `menuconfig`、`devicetree`、`config-header` 与固件编译完全正交，全链路 Write-If-Changed 零多余重编；<br>3. `convert.py --sync-upstream` 仍可基于保留的上游 `Kconfig` 增量同步生成 `CSConfig.cs`。 |
