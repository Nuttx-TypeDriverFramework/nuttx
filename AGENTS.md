# NuttX 设备树与驱动开发约定

适用于本仓库，以及配套应用、芯片包、器件包和板包的跨仓修改。当前主线是按 [v2 需求规格](Documentation/design/typed-driver-framework/v2-requirements.md) 重构：**同一份固件通过加载不同 DTB 适配同一颗芯片的多块硬件板，并可预留当前板子没用到的驱动**，首个落地产品是 ICS STM32H723ZGT6。一个外设族要纵向做完整（Host → 固件 → 板测），同一外设族从第一版起就按真实硬件的多实例模型实现。

## 开工前必读

1. [产品与系统架构总纲](Documentation/design/typed-driver-framework/PRODUCT-ARCHITECTURE.md)（#1 权威）
2. [v2 重构需求规格](Documentation/design/typed-driver-framework/v2-requirements.md)（规范性需求、接口、工作包与验收标准）
3. 本文件

[设计与实现问题审阅报告](Documentation/design/typed-driver-framework/design-and-implementation-review.md) 是背景材料。`architecture-review.md` 和其余专题文档（`core/`、`platform/`、`tooling/`、`drivers/`、`implementation/` 等）**已被 v2 取代**，与上述三份文档冲突时一律无效。不要依据它们恢复 `os_unknown`、`os_request`、`os_subscription`、BuiltIn 设备表、`.os_driver_reg` 字符串匹配、Provider 魔数 ID 等已废止的设计。

开工前沿真实编译入口追一遍“C# 声明 → Codegen 生成物 / DTB → 固件解码 → C 驱动 → 应用”，确认改动落在哪一层。

## 最高准则

- **零向后兼容，先删除**：遇到错误抽象、平行管线、多代重叠实现或死代码，直接删除并收敛为唯一实现，禁止再包一层 Adapter / Shim。不兼容旧中间格式、旧工作区格式、旧 `.csconfig` 存档。
- **一条路径**：固件只有“解码 DTB”一条启动路径；工具链只有一条生成管线；工作区只有一种格式。
- **最小化侵入上游**：修改范围限定在强类型驱动框架（`nuttx/drivers/typed/`、`nuttx/include/nuttx/typed/`）、Host 工具链（`nuttx/tools/`、`nuttx/cmake/nuttx_module_*.cmake`）、树外模块与顶层入口（`modules/`、根 `CMakeLists.txt`）。上游接缝只允许总纲第 6 章列出的几处。`sched/`、`fs/` 其余部分、`mm/`、`net/`、`libs/`、公共 `arch/` 保持原貌。**完整保留** `nuttx/`、`apps/` 下的上游 `Kconfig` 文件与 `nuttx/tools/CSConfig/Convert/convert.py --sync-upstream`。
- **同一 ELF 内没有版本握手**：禁止 `os_abi_header` 一类的样板。DTB 的 `format-version`、早期全量 DTB 的 `firmware-fingerprint` 以及运行期叠加 DTB 的 `clock-hash` 是跨二进制契约，属于必要的校验。
- **不为假想需求预留机制（严格区分运行期一次性增量叠加与热切换）**：**仍然禁止**运行中热切换或卸载设备树、修改主板既有设备、改写 `/memory-windows` / `/chosen` 或重配系统时钟/PLL、跨芯片型号单镜像与空壳外设目录；**正式支持**运行期一次性增量叠加（Apply-Once Additive Runtime Overlay，`os_platform_apply_dtb(blob, blob_bytes)`），客户基于已发布的 Board-SDK DLL 通过 `csconfig compile-dtb --base-board <board.dll>` 编译增量 FDT（以早期板级标识与 `clock-hash` 校验一致性，不锁 `firmware-fingerprint`），可跨共享相同主板与系统时钟树的固件版本复用。

## 所有者与边界

| 所有者 | 应放在这里的内容 | 禁止 |
|---|---|---|
| 板包 `modules/<V>/boards/<b>/` | **一份固件一个主板文件** `devicetree/board.cs`：主板硬件（外设实例、引脚、DMA stream、晶振与时钟方案、片外器件、设备级参数、别名 `aliases`、控制台 `chosen`）+ 固件级声明 `Firmware`（DTB 分区、预留驱动 `AlsoSupport`、可选别名、defconfig）；可选的衍生板文件 `devicetree/derived/*.cs`（只写设备拓扑、别名与 `chosen` 差异，共享主板 `Firmware` 与 `Clock`）；板级链接脚本（include Codegen 生成的 `firmware_layout.ld`）。标准单板包**零手写 `.c` 源文件** | 独立的 `product.cs`、手写板级启动胶水 `.c`（如 `board_init.c`）或 include `<arch/chip/...>`、会话数量、`ConfigName` 分支、Host 生成器、片上内存拓扑上报 C 代码、衍生板修改固件级声明 `Firmware` 或系统时钟 `Clock`、在 `AlsoSupport` 中重复列出主板已用到的驱动 |
| 芯片包 `modules/<V>/soc/<family>/` | 芯片模型（Series → Line → Package）、Provider 节点、外设节点（只返回 `CValue`）；固件侧系列公共驱动、全芯片共享 Provider（时钟、引脚、中断、DMA）、型号变体钩子 | 拼接 C 代码字符串、include 内核私有头、引用板包、在系列公共代码中写死某个型号 |
| 器件包 `modules/<V>/devices/<dev>/` | 与芯片无关的片外器件节点和驱动 | 引用任何芯片类型 |
| 驱动框架 | 公开头文件、族运行时、DTB 解码与启动（统一动态 `os_dtb_bundle` 分配）、句柄表、DMA 映射 | 厂商类型、后台框架线程、重型异步请求队列、裸 `void*`、I/O 热路径与 ISR 中的堆分配 |
| Host 工具（CSConfig） | 唯一的 Host 工具：通用模块 `Config`（配置求解）、`Hardware`（设备树契约与校验）、`Codegen`（代码与 DTB 生成）、`Cli`/`Wpf`；NuttX 专有部分（族包、`config.h` 格式、驱动表等生成器）放在 `Hosts/NuttX/` 适配层 | 通用模块中出现 NuttX 专有代码或芯片、架构、外设族特有概念（通用部分规划独立开源）；`Config` 依赖 `Hardware`/`Codegen` |
| 应用 | 通过别名和强类型 C API 使用外设；普通文件与 socket 使用 POSIX FD | 直接操作 HAL 或寄存器 |

审查时问两句：
1. **新增一块使用同一份固件的板子，需要改哪些文件？** 正确答案：只新增一个衍生板文件，生成新 DTB（前提是用到的驱动已收录或预留）。
2. **新增一个片外器件，需要改哪些文件？** 正确答案：只新增器件包；要让同一份固件支持它，在主板文件的 `AlsoSupport` 中预留，并在用到它的板子文件里声明。

## 头文件与路径

- 树外模块只能 include `nuttx/include/` 下的公开头文件；`<nuttx/typed/backend/*_storage.h>` 只允许被生成物 include。
- 所有自研代码使用命名空间式路径：公开契约写 `<nuttx/typed/...>`、`<arch/chip/...>`、`<generated/typed/...>`；内核或测试内部头从所属仓库根起算写完整路径（如 `#include "drivers/typed/uart/uart_internal.h"`）。**全仓禁止 `#include "../..."`。**

## 设备树与代码生成

- 设备树用 C# 编写。固定资源通过具名、强类型成员引用；接线直接表达信号到引脚的对应关系；寄存器地址、AF 数字和厂商常量由芯片包维护。
- 同系列共用能力只定义一次，型号和封装只描述差异。每项硬件事实只在一处声明，C 侧需要的芯片事实（内存窗口、优先级范围等）由 Codegen 生成，不在 C 中手写第二份。
- **芯片包和器件包只返回数据**（`CValue`），C 代码和 DTB 统一由 CSConfig 的 Codegen 模块生成。生成物中禁止出现函数体。
- Host 校验只执行一次，错误信息格式为 `<文件>:<成员> OSCFG_<类别>: <描述>`；必须包含“衍生板与固件匹配”的检查（驱动已收录、必需别名齐全）。
- **驱动收录**：主板文件中声明的设备所需的驱动自动编入固件；`AlsoSupport` 只列预留驱动。每个驱动的 CSConfig 符号（如 `OS_SPI`、`W25QXX`）在驱动所在目录的 `CSConfig.cs` 中声明为无提示符号，取值只由 `board.cs` 推导，menuconfig 中只读并显示来源。
- 设备树只向 CSConfig 推导客观物理事实（`ARCH_*`、`*_HAVE_*`、频率、Flash/RAM 边界）和配置依赖；编译 ABI（`ARCH_FPU`、`ARM_FPU_ABI_SOFT` 等）、勘误开关（`ARMV7M_BASEPRI_WAR` 等）和硬件单元启用策略（Cache、TCM、MPU、`BOOT_RUNFROMFLASH` 等）由 CSConfig 完全掌控。
- 修改生成器和真实构建入口，不要手改生成物。Host 产物和缓存全部位于 `<build>/` 下，禁止写入 `AppData`。
- **单一驱动框架**：`convert.py --sync-upstream` 必须通过 `product-scope.json` 剔除上游芯片、旧板、外部物理器件，以及旧的 `ioctl`/Upper-Half 物理驱动框架（`drivers/serial`、`drivers/timers`、`drivers/ioexpander` 等）及其调试宏和 `apps/` 示例。

## 固件实现

- **启动**：芯片包 `__start()` 中先执行 Stage 0（直接从生成在 `typed_firmware.c` 中的强类型 C `const` 结构体读取系统时钟与可选早期串口参数，配 PLL、开 MPU/Cache、点亮早期串口并向框架注册芯片无关生命周期钩子，零早期 Flash DTB 访问，绝不在早期盲区跑 FDT 树解析）；上游公共 ARMv7-M 向量表和 `start()` 保持不变。之后由驱动框架 `drivers/typed/platform/boot.c` 统一实现的 `board_late_initialize()` 执行 `os_platform_boot_late`：先核验 SoC 内存拓扑与 MPU/Cache 策略、再调用 `os_platform_boot_partition`（完整校验外部 Flash 分区中的纯标准 FDT `0xd00dfeed`，失败则回退到内嵌默认 DTB `g_os_default_dtb`、解码 FDT 并同步实时内存窗口、解析别名、按 Stage 10..60 父先子后 probe）、再完成 `os_console_late_initialize` 控制台交接、随后退役未认领的早期串口资源，最后输出启动横幅并调用可选弱钩子 `os_board_late_hook()`。DTB 是不可信输入，固件必须完整校验。
- **原厂库使用规则**：由内核外设族层统一托管多域可达性、Cache 同步、分片 Bounce 与 `Poll / Irq / Dma` 三态传输分流后，芯片适配层按显式 `poll` / `irq` / `dma` 槽位实现**控制面 HAL + 数据面 LL/HAL**（例如控制面使用 `HAL_UART_Init` / `HAL_SPI_Init` 完成外设配置，数据面通过共享 `stm32h7_dma` Provider 与 `LL_USART_*` / `LL_SPI_*` 执行零开销传输；握手阶段与主控外设极短微包允许直接走 `poll` 短轮询，见 [ADR-005](Documentation/design/typed-driver-framework/adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)）。禁止直接裸写寄存器位域（`regs->CR1 |= ...`、`GPIOx->MODER`、`getreg32/putreg32`），禁止用基址加步长猜端口或手算门控位。中断通过 IRQ Provider 挂接。
- **执行与会话模型（零 `void*`）**：常规收发采用同步阻塞、带截止时间、可跨任务中止；传输模式（`Poll` / `Irq` / `Dma`）完全在 `board.cs` 设备树静态声明（应用 API 零感知）；流式外设（如 UART）采用极简 `open → send / read → close` 模型，在 `Irq` / `Dma` 接收下由统一动态 DTB 解码器（`os_dtb_bundle`）按声明的 `CRefStorage` 内存域从对应片上 DMA 堆或主 RAM 分配单一路可缓存循环接收环，`open` 时自动启动后台接收并由 `os_uart_read` 安全拷入调用者任意 `buf`（纯发送口或显式 `Poll` 接收口 `rx_ring_bytes = 0`，`Poll` 接收须向开发者明确披露无后台蓄水池与等待期占 CPU 的物理约束）；提供零后台线程的侵入式底层事件回调（严禁在回调内阻塞）；后端与监听器一律采用侵入式结构体指针配合 `OS_CONTAINER_OF`，禁止裸 `void*`。点对点外设（UART）单会话独占，共享总线（SPI/I2C）支持多从机多会话并发与事务互斥仲裁。不使用框架后台线程，也不用工作队列推进数据路径。
- **句柄**：所有对外句柄都是带代际号的值类型；统一返回状态 `os_result` 精确压缩为 8 字节（单对 64 位寄存器传值）。
- **DMA 与全可缓存内存安全**：全片保持标准可缓存内存布局（不在链接脚本中强制划分专门的 Non-Cacheable 区），统一依靠 Cache Line（32B）独占对齐与显式 D-Cache `Clean` / `Invalidate` 保证一致性；内核外设族层全权托管调用者缓冲区与单内核循环接收环的可达性与对齐分流（TX 写回 Clean、RX 对齐双 Invalidate、非对齐首尾或不可达 DTCM/片外窗口自动经普通可缓存段内 `_Alignas(cache_line)` Bounce 块分片中转），芯片层只面向已洗净的安全地址工作；严禁对共享 Cache Line 的非对齐 RX 缓冲区直接 Invalidate，数据面显式禁 Bounce 时严禁静默改用轮询。
- **多实例**：每个实例拥有自己的 HAL handle、IRQ/DMA 上下文、收发状态和关闭状态。允许共享实现和内存池，但数据与状态必须归属正确的实例。关闭 A、切换控制台、改变节点顺序，都不能影响 B。禁止复制“串口一驱动”“串口二驱动”来通过双口测试。
- 框架以 C 为接口，本阶段不增加 C++ 或托管包装。

## 审阅与验收

- 复杂设计、实现和审核积极使用子 agent；使用 **GPT-6.2 Astra，极高推理强度**，除非用户另行指定。派工写明所属工作包、所属层、文件范围、依赖和验收条件，并附上本节“开工前必读”的三份文档。实现者与独立审阅者分开。
- 需求含糊且选项会改变接口、责任边界或硬件行为时，动工前问清。实现暴露设计问题时，提出具体场景和修订方案，经讨论和独立审阅后同步修订需求规格。临时审阅记录放工作区 `Temp/`。
- 测试集中在能区分正确与错误实现的场景。多实例：用**同一份 ELF** 同时打开两路，给两路不同数据，核对数据来源；关闭一路后另一路仍可收发。多硬件：**同一个固件镜像**分别配主板 DTB 和衍生板 DTB 验证。涉及禁用或冲突时选一个对应负例。
- 交付时分别说明源码修改、Host 生成、编译链接、Host 测试、真实板测各覆盖了什么、没有覆盖什么，报告实际产物与限制（例如验证了 DMA 完成中断路由，不代表验证了实物总线搬运）。评审聚焦正常流程、互操作、MCU 资源与性能、数据完整性；保留真实输入校验和防数据丢失的错误处理，避免无实际需求的防御。
