# 产品与系统架构总纲（Product & Architecture Charter）v2

> **文档定位**：本工作区的 **#1 权威产品定义与系统架构宪章**。
> **实施依据**：具体需求、接口与工作包见 [v2 重构需求规格](v2-requirements.md)（规范性文档）；问题诊断与设计推导见 [设计与实现问题审阅报告](design-and-implementation-review.md)（背景材料）。
> **修订记录**：2026-11-27 按 v2 需求规格整体改写。旧版本（以 BuiltIn 为主、Local-COM `os_unknown`、异步请求与事件订阅）已废止，可从版本历史查阅。

---

## 1. 产品定位

### 1.1 我们要解决的问题

1. **同一份固件适配多种硬件**。工业产品通常有多种板子（不同接线、不同外设组合与片外器件），但芯片与系统时钟方案相同。为每种板子单独编译、单独测试、单独发布固件，维护成本随板子数量成倍增长。**本产品的第一功能是：一份固件可以运行在多块板子上，每块板子对应一份纯标准格式的二进制设备树（DTB，`0xd00dfeed`），烧录不同的 DTB 即可适配不同的板子；固件还可以预留当前板子没有用到的驱动（例如 SPI、W25Qxx），供以后的板子直接使用。**
2. **弱类型的外设接口**。`open/read/write/ioctl(fd, cmd, void*)` 把结构化外设压扁成字节流，编译器无法检查参数类型，帧边界、零拷贝接收、超时、取消、关闭排空都缺乏统一语义。
3. **硬件配置错误要到上板才发现**。引脚复用、时钟、波特率误差、DMA 争用散落在 Kconfig、文本 DTS 和宏里，确定性的物理错误往往到固件烧录后外设静默失效才被发现。
4. **魔改 RTOS 变成无法升级的孤岛**。芯片与板级代码散落在内核仓，逐渐丧失合入上游修复和演进的能力。

### 1.2 产品公式：四个自研支柱 + 一个纯净上游锚点

| 组成 | 位置 | 职责 |
|---|---|---|
| **支柱一：强类型驱动框架** | `nuttx/include/nuttx/typed/`、`nuttx/drivers/typed/` | 每个外设族一套强类型、同步阻塞的 C API；带代际号的值句柄；DTB 解码与分级启动；DMA/Cache/内存域安全契约 |
| **支柱二：可执行 C# 设备树** | 硬件模型位于 `modules/`；通用契约位于 `nuttx/tools/CSConfig/Hardware/` | 用强类型 C# 描述芯片与板级接线；一份固件由一个主板文件 `board.cs` 定义（主板硬件 + 固件级声明）；Host 构建期完成全部物理校验 |
| **支柱三：树外模块包** | `modules/<Vendor>/` | 芯片包（芯片模型 + 驱动 + Provider）、片外器件包（与芯片无关）、板包（主板文件与可选的衍生板文件） |
| **支柱四：CSConfig 统一工具** | `nuttx/tools/CSConfig/` | **唯一的 Host 工具**：同一进程内加载设备树、把芯片事实注入配置求解（选定 H723 即锁定 ARM，隐藏其它架构选项）、求解内核配置、统一生成固件侧 C 代码与每块板的 DTB。通用部分不含 NuttX 专有代码，**规划独立开源**；NuttX 专有部分位于 `Hosts/NuttX/` 适配层。`convert.py --sync-upstream` 吸收上游 Kconfig |
| **锚点：上游 NuttX 核心** | `sched/`、`fs/`、`mm/`、`net/`、`libs/`、公共 `arch/` | 保持原貌，只通过极少数明确列出的接缝协作（第 6 章） |

---

## 2. 最高工程准则

1. **零向后兼容，先删除**。错误抽象、平行管线、多代重叠实现、死代码，一律直接删除并收敛为唯一实现，禁止叠加 Adapter / Wrapper 兼容层。
2. **一条路径**。固件只有一条启动路径（解码 DTB），工具链只有一条生成管线，工作区只有一种格式。
3. **编译期能确定的事，不留到运行期；运行期必须处理的事，不假装编译期已经保证**。驱动、Provider、配置结构体类型、别名在编译期确定并由编译器检查；设备实例来自 DTB，在固件中作为不可信输入完整校验。
4. **同一个 ELF 内部没有版本握手**。禁止 `os_abi_header` 一类的伪跨进程仪式。DTB 跨越了二进制边界，其 `format-version`、整包校验以及早期全量 DTB 的 `firmware-fingerprint`（或运行期叠加 DTB 的 `clock-hash`）是必要的跨二进制契约，不属于被禁止的仪式。
5. **不为假想需求预留机制，严格区分运行期一次性增量叠加与热切换**。没有真实产品需求的能力（运行中热切换或卸载整份设备树、修改主板已有设备、改写 `/memory-windows` / `/chosen` 或重配系统时钟/PLL、空壳外设目录、跨芯片型号的单镜像）**仍然严格禁止**。面向已发布固件的**运行期一次性增量叠加（Apply-Once Additive Runtime Overlay）**是正式支持的一等扩展能力：客户基于随固件发布的 Board-SDK DLL（`<board>.board.dll` 等）通过 `csconfig compile-dtb --base-board <board.dll>` 编译标准 FDT 增量叠加包，在运行期通过媒体无关的 `os_platform_apply_dtb(blob, blob_bytes)` 一次性完成校验、冲突预检与新增外设探测；叠加包以早期启动板级标识与 `clock-hash` 保证硬件一致性（不绑定 `firmware-fingerprint`），可在共享相同主板与系统时钟树的多版固件间直接复用。
6. **最小化侵入上游**。修改范围见第 6 章。

---

## 3. 工程角色与目标体验

### 3.1 应用工程师

- 普通文件、目录、管道、网络 socket：使用标准 POSIX FD。
- 物理外设：使用强类型、**零 `void*`** 的 C API，通过**别名**（对应 Linux 设备树的 `aliases`）打开设备，代码与板子无关。
- 所有可能阻塞的调用都带截止时间；另一个任务可以中止阻塞中的调用；没有后台框架线程，接收数据直接拷入用户缓冲区，同时支持零后台线程的轻量侵入式底层事件回调（供任务唤醒使用）。

```c
#include <nuttx/typed/uart.h>
#include <generated/typed/devices.h>

os_result modbus_task(void)
{
  os_uart uart;
  uint8_t buf[256];
  os_uart_rx_info info;

  OS_TRY(os_uart_open(OS_ALIAS_MODBUS, &uart));        /* A 板上是 USART1，B 板上是 USART3；配置含接收环时自动启动后台接收 */
  for (;;)
    {
      if (os_uart_read(uart, buf, sizeof(buf), OS_DEADLINE_MS(500), &info).code == OS_OK)
        {
          handle_frame(buf, info.bytes_read);          /* 从单内核循环环按行 Invalidate 拷入任意用户 buf（含 DTCM/栈缓冲） */
        }
    }
}
```

### 3.2 单板硬件工程师（板子作者）

**一份固件只有一个主板文件 `board.cs`**，同时描述两件事：

- **主板硬件**：外设实例与引脚、可用的 DMA stream、晶振与时钟方案、片外器件及其总线挂接、设备级参数（波特率、接收模式、缓冲区大小、是否使用 DMA）、别名（`aliases`）和控制台（`chosen`）。它生成内嵌在固件中的默认 DTB。
- **固件级声明**（`Firmware` 段）：只写**主板设备隐含需要之外**的内容，包括 DTB 分区地址、预留驱动 `AlsoSupport`（例如主板没有 SPI，但要让以后的板子可以用 SPI 和 W25Qxx）、只在部分板子上存在的可选别名。主板上用到的驱动自动编入固件，不需要重复声明。

另一块板子要用同一份固件时，为它写一个**衍生板文件**：继承主板文件（共享主板的固件级声明与系统时钟方案），只写设备拓扑、别名与控制台差异，生成自己的纯标准 FDT（`.dtb`）；它不能修改固件级声明或系统时钟方案。

- IDE 补全即数据手册：`chip.USART1`、`chip.PA9`、`chip.DMA1.Stream0`，不存在的引脚和外设在类型层面写不出来。
- 以下错误在 Host 构建时报错，并指向具体文件和字段：引脚未引出或不支持该复用、PLL/VCO/总线频率越界、波特率误差超限、引脚/外设/DMA/IRQ 争用、衍生板用到了未收录的驱动、缺少必需的别名。
- 禁止在 `board.cs` 中写会话数量或任何按配置名的分支。

### 3.3 芯片与驱动工程师

- 芯片包位于 `modules/<Vendor>/soc/<family>/`，与内核仓解耦，只依赖公开头文件。
- **只提供数据，不写代码生成器**：芯片模型（Series → Line → Package，引脚数据来自原厂 XML 并校验哈希）、Provider 节点、外设节点。节点返回带类型的 C 值（`CValue`），C 代码和 DTB 由通用层生成。
- **系列与型号分离**：系列公共驱动和全芯片共享 Provider（时钟、引脚、中断、DMA）面向整个系列编写；型号差异只放在型号子目录的变体钩子和数据中。
- **原厂库使用规则**：内核外设族层统一包办 DMA 可达性、Cache 同步、分片兜底与 `Poll` / `Irq` / `Dma` 三态传输分流后，芯片适配层按显式 `poll` / `irq` / `dma` 槽位采用**控制面 HAL + 数据面 LL/HAL** 对接原厂库（如控制面调用 `HAL_UART_Init` / `HAL_SPI_Init`，数据面通过芯片共享 DMA Provider 与 `LL_*` 驱动传输；设备识别握手与极短微包允许直接使用 `poll` 短轮询完成；未支持的槽位可留 `NULL` 由构建期静态校验）。禁止直接裸写寄存器位域。

### 3.4 片外器件驱动工程师

片外器件包（如 W25Qxx）位于 `modules/<Vendor>/devices/`，**只依赖通用契约和族包，不引用任何芯片类型**，同一份代码可以挂在任何芯片的总线下。

### 3.5 平台维护者

- 上游核心保持原貌，同步上游时低冲突。
- 完整保留 `nuttx/`、`apps/` 下的上游 `Kconfig`；拉取上游后执行 `python nuttx/tools/CSConfig/Convert/convert.py --sync-upstream`，按 `product-scope.json` 增量同步软件配置，并剔除上游芯片、旧板和旧的 `ioctl`/Upper-Half 物理驱动框架。
- 构建期 100% 由 C# 完成配置求解与代码生成，不调用 Python Kconfiglib。

---

## 4. 架构与数据流

### 4.1 总览

```mermaid
flowchart TB
  subgraph Host["Host 构建期：CSConfig 单一工具（单进程，产物全部位于 build 目录）"]
    MB["主板文件 board.cs<br/>主板硬件 + 固件级声明"]
    DB["衍生板文件（可选，多份）"]
    SOC["芯片包 Host 程序集"]
    DEV["片外器件包"]
    FAM["族包（NuttX 适配层）"]
    CG["CSConfig.Codegen"]
    CS["CSConfig.Config 配置求解"]
    MB --> CG
    DB --> CG
    SOC --> CG
    DEV --> CG
    FAM --> CG
    MB -->|"芯片事实 + 驱动符号（OS_UART、OS_SPI、W25QXX ...）"| CS
  end
  CG -->|"驱动表 / 解码表 / 时钟与早期串口 C 结构体 / 别名表 / Flash 布局 / 内嵌默认 DTB"| FW["固件（一份）"]
  CS -->|"config.h：决定编译哪些驱动"| FW
  CG -->|"每块板一份纯标准 FDT"| DTB["*.dtb、*-dtb.hex"]
  subgraph MCU["上电"]
    S0["Stage 0：读取编译期 C 结构体<br/>配 PLL + 开 MPU/Cache + 点亮早期串口 + 注册 SoC 钩子"] --> NX["nx_start（drivers_initialize 注册早期 /dev/console）"]
    NX --> BOOT["标准框架 board_late_initialize → os_platform_boot_late<br/>1. memory_init / memory_sync（先于任何 probe）→ 2. os_platform_boot_partition（校验/回退标准 FDT + Stage 10..60 父先子后 probe）<br/>→ 3. os_console_late_initialize → 4. early_retire（退役未认领早期串口）→ 5. [TYPED-BOOT] + 可选弱钩子 os_board_late_hook"]
    BOOT --> APP["应用任务"]
  end
  FW --> MCU
  DTB --> MCU
```

### 4.2 分层与依赖规则

| 层 | 位置 | 允许依赖 | 禁止 |
|---|---|---|---|
| 应用 | `apps/`、客户应用 | `<nuttx/typed/*.h>`、`<generated/typed/devices.h>`、POSIX | 直接操作 HAL 或寄存器；对硬件外设使用 `ioctl` |
| 板包 | `modules/<V>/boards/<b>/`（`module.json`、`devicetree/board.cs`、可选 `derived/*.cs`、`configs/<profile>.csconfig`、`native/include/board.h` 与链接脚本；纯声明式标准单板零 `CMakeLists.txt` 且零手写 `.c`） | 芯片包、器件包公开模型 | 手写板级启动胶水 `.c` 或引用 `<arch/chip/...>`；会话数量；`ConfigName` 分支；Host 生成器；C 代码字符串；衍生板修改固件级声明或系统时钟方案 |
| 芯片包 | `modules/<V>/soc/<family>/` | 通用契约、族包；`<nuttx/typed/*.h>`、`<nuttx/typed/backend/*.h>`；原厂 HAL/LL/SPL；公共 `arch/` 原语 | 拼接 C 代码字符串；include 内核私有头；引用板包；在系列公共代码中写死某个型号 |
| 片外器件包 | `modules/<V>/devices/<dev>/` | 通用契约、族包；公开头文件 | 引用任何芯片类型 |
| 驱动框架 | `nuttx/include/nuttx/typed/`、`nuttx/drivers/typed/` | 上游内核基础原语 | 厂商类型；后台框架线程；重型异步请求队列；公开与后端契约中的裸 `void*` |
| Host 工具（CSConfig） | `nuttx/tools/CSConfig/`、`nuttx/cmake/nuttx_module_*.cmake` | .NET 标准库、Roslyn | 通用模块（`Config`/`Hardware`/`Codegen`/`Cli`/`Wpf`）中出现 NuttX 专有代码，或芯片、架构、外设族特有概念；`Config` 依赖 `Hardware`/`Codegen`；`Codegen` 依赖 `Config` |
| 上游锚点 | `sched/`、`fs/`、`mm/`、`net/`、`libs/`、公共 `arch/` | 自身与 `config.h` | 散落树外芯片或业务补丁 |

---

## 5. 核心设计准则

> 本章是原则性摘要。精确定义以 [v2 需求规格](v2-requirements.md) 第 2 节（DEC-1 至 DEC-17）与第 5–7 节为准。

1. **纯标准 FDT（`0xd00dfeed`）是唯一的设备实例来源，系统时钟与早期串口生成为编译期 C 结构体**。`.dtb` 为 100% 纯净的标准大端 FDT（不含任何定长前置引导头或时钟树参数），只描述设备实例、资源、别名与内存窗口；PLL 时钟树与可选的早期轮询串口由 Codegen 生成为强类型 `const` C 结构体编入 `typed_firmware.c`，供 Stage 0 直接读取完成早期初始化（零早期 Flash DTB 访问）；进入 `nx_bringup` 后由 `os_platform_boot_partition` 完整校验外部 Flash 分区的标准 FDT（未烧录、CRC 错误或指纹不匹配时自动回退至内嵌默认 DTB）并解码启动。SD 卡只作为更新通道。不存在 BuiltIn 第二条设备表路径。
2. **类型由编译器检查，全面消除裸 `void*`**。驱动用 `OS_DRIVER(sym, cfg_type, probe)` 定义，配置类型名固定为 `<sym>_config_t`；字节缓冲统一用 `uint8_t *`，后端与事件监听器统一用侵入式基类结构体指针（配合 `OS_CONTAINER_OF`）；DTB 解码表用 `offsetof`/`sizeof` 对照真实头文件生成。
3. **驱动收录**。主板文件中声明的设备所需的驱动自动编入固件，`AlsoSupport` 只列预留驱动；驱动对应的 CSConfig 符号只由 `board.cs` 推导，在 menuconfig 中只读。驱动与 Provider 是链接期对象，设备与驱动的绑定通过 Host 生成的驱动表完成；Provider 由对象指针引用，没有注册表和魔数 ID。DMA 是与时钟、引脚、中断并列的资源。
4. **别名**。对齐 Linux 设备树的 `aliases` 与 `chosen`：应用面向的名字和外设族在编译期固定；指向哪个物理设备由 DTB 决定。主板上的别名对所有板子都是必需的，缺失或其设备 probe 失败则启动失败；可选别名缺失时打开返回 `OS_NOT_FOUND`。
5. **执行、会话与存储双轨模型**。常规读写采用同步阻塞、带截止时间、可跨任务中止，串口接收直接拷入用户 `buf`；同时提供零后台线程的轻量侵入式底层事件回调（供上层任务发信号量或 `/dev/console` 唤醒使用）；删除重型异步请求、16KB 事件环和框架后台线程。点对点外设（如 UART）单会话独占，共享主控总线（如 SPI、I2C）天然支持多从机多会话并发与事务级互斥仲裁。存储设备按物理介质分层双轨演进：无内部 FTL 的裸 NOR/NAND Flash（如 `W25Qxx`）归属 `OS_FAMILY_MTD`（`<nuttx/typed/mtd.h>`）；自带内部 FTL 的托管块介质（SD/microSD/eMMC）直走第 5 外设族 `OS_FAMILY_BLOCK`（`<nuttx/typed/block.h>`，底层共享芯片无关协议核 `CONFIG_OS_SDMMC` `<nuttx/typed/backend/sdmmc.h>`），并在族层统一仲裁强类型 `os_block` 裸块会话与可选 NuttX VFS 块设备挂载会话的互斥与 FIFO 扇区串行化。
6. **句柄**。所有对外句柄都是带代际号的值类型，旧句柄必定被拒绝。
7. **全可缓存内存、内核全托管 DMA 与 `Poll / Irq / Dma` 三态传输契约（[ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)）**。全片保持标准可缓存内存布局，**不在链接脚本中强制划分 Non-Cacheable 专区**，统一通过 32B Cache Line 独占对齐与显式 D-Cache `Clean` / `Invalidate` 保证一致性；传输模式（`Poll` 线程态开中断轮询、`Irq` 硬件中断、`Dma` 总线搬运）**一律在 `board.cs` 设备树中静态声明**（流式外设支持收发独立选择），应用层 `open / send / read / transfer` 保持硬件无关，严禁在应用 API 中暴露轮询/中断切换开关。`Dma` 模式下由内核外设族层全权托管可达性、对齐检查与 `_Alignas(cache_line)` Bounce 兜底（主控外设极短微包允许自动借道 `Poll` 快径），数据面在显式禁 Bounce 时严禁静默降级；选用 `Poll`（尤其是异步 `UART RX Poll`）时须向开发者明确披露无后台蓄水池与等待期占用当前线程 CPU 的物理边界。
8. **配置归属**。设备级参数（波特率、接收模式、缓冲区大小、是否使用 DMA）写在 `board.cs` 的设备声明上，随 DTB 下发；内核软件配置属于 CSConfig。设备树只向 CSConfig 推导客观物理事实（`ARCH_*`、`*_HAVE_*`、频率、Flash/RAM 边界）和驱动符号，绝不锁死编译 ABI、勘误开关或硬件单元启用策略。
9. **I/O 热路径零堆分配与统一动态 `os_dtb_bundle` 控制面分配**。外设族 I/O 数据热路径与 ISR 上下文严禁使用堆分配；基础启动 DTB（`os_dtb_decode_boot`）与运行期叠加 DTB（`os_dtb_decode_overlay`）共享唯一的动态分配单元 `os_dtb_bundle`（零 `.bss` 静态设备池、私有状态池、配置 Arena 或存储池）：设备描述符、资源数组、配置 Arena、外设族运行时实例（`fam->dev_stride`/`dev_align`）与驱动私有状态（`driver->priv_size`/`priv_align`）均按 DTB 实际内容由有界动态内存分配并由 `os_dtb_bundle_free()` 统一释放；声明了显式 `memory-domain` 的 `CRefStorage` 缓冲区在 `pre_alloc_mem_sync` 同步完实时内存拓扑与片上 DMA 堆后，严格从对应片上 DMA 堆动态分配（缺省 `memory-domain` 时优先从一级片上快堆 `OS_DMA_HEAP_ONCHIP_FAST` 分配，无 DMA 拓扑时回落主 RAM），彻底消除编译期写死容量上限与静态池内存浪费。
10. **单一驱动框架与强类型多路等待**。全系统只有强类型驱动框架；上游旧的物理驱动框架及其示例由 `convert.py` 剔除。除 `/dev/console` 字符终端适配器及 `OS_FAMILY_BLOCK` 为对接标准文件系统（如 `fs/fat`）按 `vfs_path` 可选导出的标准块设备节点（如 `/dev/sd0`）外，不提供任何 POSIX 字符设备 `ioctl` 形式的硬件外设访问，也禁止为物理外设引入 POSIX VFS `poll`/`select` 与 `fd` 多路等待；多事件源汇聚统一由零 VFS、零堆、强类型 $O(1)$ 侵入式 `os_waitset`（`<nuttx/typed/waitset.h>`、`<nuttx/typed/waitset_adapters.h>`、`drivers/typed/core/waitset.c`）提供。

---

## 6. 上游接缝

只允许以下接缝，新增接缝需要用户批准：

| 接缝 | 位置 | 用途 |
|---|---|---|
| 启动挂接 | 框架统一提供的 `board_late_initialize()`（位于 `drivers/typed/platform/boot.c`） | 执行标准化启动流水线 `os_platform_boot_late`（`memory_init` → `os_platform_boot_partition` → `os_console_late_initialize` → `early_retire` → 可选弱钩子 `os_board_late_hook`） |
| 命名空间守卫 | `fs/inode/fs_typed_namespace.*` 及 `fs_inodereserve.c` 中的一处调用 | 禁止 VFS 在 `/dev/typed` 下注册节点 |
| 控制台注册 | `drivers/drivers_initialize.c` 中的一处调用 | 注册 `/dev/console` 适配器 |
| VFS 块设备桥接 | `drivers/typed/block/block_vfs.c` 调用上游既有 `register_blockdriver` / `unregister_blockdriver` | 将配置了非空 `vfs_path`（如 `/dev/sd0`）的 `OS_FAMILY_BLOCK` 设备桥接至标准文件系统（如 `fs/fat`），`nuttx/fs/` 自身保持零改动 |
| 统一网络设备薄桥 | `drivers/typed/net/netdev_bridge.c` 调用上游既有 `netdev_lower_register` / `netdev_lower_unregister` / `netdev_lower_carrier_on` / `netdev_lower_carrier_off` / `netdev_lower_rxready` / `netdev_lower_txdone` | 将 `OS_FAMILY_USB_NET`（如 `usb0`）与 `OS_FAMILY_ETH`（如 `eth0`）统一接入标准 POSIX Socket / TCP/IP 协议栈，对上游 `nuttx/net/` 与 `nuttx/drivers/net/` 均保持零行改动，不暴露字符设备或 `ioctl` |
| 芯片启动 | 芯片包中的 `__start()` | 上游公共 ARMv7-M 向量表与 `start()` 保持不变 |

---

## 7. 验收试金石

任何架构演进、新外设或新芯片接入，在合入主干前都必须对以下问题回答“是”：

| 编号 | 问题 | 合格标准 |
|---|---|---|
| Gate 1 新板子 | 新增一块使用同一份固件的板子（换接线、换外设组合与片外器件），是否只需要新增一个衍生板文件？ | 不改固件、不改芯片包、不改内核；生成一份新 DTB 烧录即可（前提是用到的驱动已在主板文件中收录或预留） |
| Gate 2 同系新型号 | 芯片包新增同系列型号，是否只需新增型号数据与变体钩子？ | 系列公共驱动与共享 Provider 零修改 |
| Gate 3 新外设族与片外器件 | 新增 SPI 与挂在其上的 W25Qxx，是否不需要修改 CSConfig 通用模块和任何已有的芯片节点？ | 是；W25Qxx 包中不出现任何芯片类型 |
| Gate 4 类型一致性 | 删除驱动配置结构体的一个字段而不重新生成，是否编译失败？ | 是 |
| Gate 5 公开头文件隔离 | 树外模块移除所有内核私有头搜索路径后，能否零警告编译？ | 是 |
| Gate 6 不可信 DTB | 截断、CRC 错误、指纹不匹配、字段越界的 DTB，是否都被拒绝并回退到默认 DTB，且不会崩溃？ | 是（有 Host 模糊测试覆盖） |
| Gate 7 上游同步与策略边界 | `convert.py --sync-upstream` 是否剔除了旧驱动框架？设备树是否没有锁死编译 ABI、勘误与硬件单元启用策略？ | 是 |
| Gate 8 MCU 体量与原厂库纪律 | 是否没有版本握手、没有后台框架线程、没有空壳目录、没有重复校验、没有裸寄存器位操作？ | 是 |

---

## 8. 文档体系与优先级

| 优先级 | 文档 | 作用 |
|---|---|---|
| 1 | 本总纲 | 产品定义、原则、边界、试金石 |
| 2 | [v2 需求规格](v2-requirements.md) | 规范性需求、接口、工作包与验收标准 |
| 3 | [nuttx/AGENTS.md](../../../AGENTS.md) | 日常工程约定与审阅验收纪律 |
| 4 | [架构概要](ARCHITECTURE-OVERVIEW.md)、[公开 API 索引](API-INDEX.md) 与 [ADR 决策记录](README.md) | 运行机制速览、自动生成的真实头文件符号清单及关键架构与演进决策（`ADR-001` 至 `ADR-005`） |
| 背景 | [设计与实现问题审阅报告](design-and-implementation-review.md) | 问题诊断与设计推导 |
