# 强类型驱动框架 v2 重构需求规格（规范性文档）

> **文档性质**：本文是**规范性需求**，供实施 agent 直接执行。凡写成“必须 / 禁止”的条目都是硬性要求；没有写到的实现细节，由实施者自行决定，但不得违反本文。
> **背景材料**：[design-and-implementation-review.md](design-and-implementation-review.md)（问题诊断与设计推导）。两者冲突时**以本文为准**。
> **生效状态**：WP0 已于 2026-11-27 完成（总纲、`nuttx/AGENTS.md`、工作区 `AGENTS.md`、README 已与本文对齐，`architecture-review.md` 已归档）。本文立即生效。
> **版本**：2026-11-29（修订：删除定长前置头 `os_dtb_early_header`，`.dtb` 收敛为 100% 纯标准 FDT `0xd00dfeed` 且不再含时钟数据，系统时钟与 Stage 0 早期串口直接生成为强类型 C `const` 结构体编入固件；取消独立的 `product.cs`，固件级声明并入 `board.cs`；“角色”更名为“别名”；[ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md) 全可缓存内存 + 内核全托管 DMA 控制反转 + 控制面 HAL / 数据面 LL + 单内核循环接收环 `open -> send / read -> close` 定稿，`os_result` 压缩至精确 8 字节，新增板级 `ExternalMemoryWindows`）

---

## 1. 背景与目标

### 1.1 一句话目标

**同一份固件镜像，通过加载不同的二进制设备树（DTB），运行在同一颗芯片的多种硬件板上。** 应用通过强类型、同步阻塞的 C API 访问外设；从 C# 硬件描述到 C 驱动，类型由编译器检查。

### 1.2 产品需求（按优先级排序）

| 编号 | 需求 | 说明 |
|---|---|---|
| R1 | **单固件多硬件** | 一份固件可以运行在多块接线不同的板子上。每块板对应一份 DTB，DTB 存放在 Flash 的固定分区。烧录不同的 DTB 即可适配不同的板子，不需要重新编译固件 |
| R2 | **固件可以预留驱动** | 固件除了编入当前板子用到的驱动，还可以额外编入当前板子没有用到的驱动（例如 SPI、W25Qxx）。之后的板子只要在 DTB 中声明了对应硬件，就能直接使用，不需要重新编译固件 |
| R3 | **应用代码与板子无关** | 应用通过“别名”（如 `modbus`、`debug`、`storage`）访问外设。同一个别名在不同板子上可以指向不同的物理外设，应用代码不用改 |
| R4 | **强类型外设 API（同步读写 + 轻量底层事件通知）** | 不使用 `open/read/write/ioctl`，不使用裸 `void*`。每个外设族提供强类型同步阻塞 API（带截止时间与外部 `abort`），并提供零后台线程的轻量底层事件回调（供上层任务唤醒或 `/dev/console` 通知使用） |
| R5 | **构建期物理校验** | 引脚复用、时钟树、波特率误差、DMA 和引脚冲突、衍生板与固件的匹配性，都在 Host 构建时报错，错误信息指向 C# 源文件的具体字段 |
| R6 | **类型由编译器检查** | Host 生成的配置数据和 C 驱动使用的结构体之间，字段或类型不一致时必须编译失败 |
| R7 | **SoC 维护者不写代码生成器** | SoC 包只提供芯片模型和“带类型的数据”，C 代码和 DTB 统一由 CSConfig 生成 |
| R8 | **最小化侵入上游 NuttX** | 只允许修改第 9 节列出的范围 |

### 1.3 范围假设

- 同一份固件支持的所有板子使用**同一颗芯片型号**。不支持一个镜像跨芯片型号运行。
- 首个落地芯片是 STM32H723ZGT6，首个落地板是 `ics-stm32h723zg`。
- 首个外设族是 UART；SPI + W25Qxx（MTD）作为第二个外设族，用来验证抽象（WP9）。

---

## 2. 已确定的设计决策

以下决策已经确定，实施时不得更改。如果确有必要更改，需要先征得用户同意。

| 编号 | 决策 |
|---|---|
| DEC-1 | **固件只有一条启动路径：解码 DTB**。删除 BuiltIn（把设备表直接生成为 `const` 结构体）模式。主板的设备描述也生成为 DTB，并内嵌在固件中作为默认 DTB。 |
| DEC-2 | **执行模型**：常规数据收发由应用任务同步阻塞调用（带 `deadline` 与跨任务 `abort`），**删除** `typed_engine`、`typed_dispatch` 两个全局后台线程，删除重型 `os_request` 异步队列和带 16KB 环形缓冲的 `os_subscription`。同时保留**轻量的底层事件通知回调**（侵入式监听器 `os_*_listener`，在中断/底层唤醒上下文直接通知上层发信号量或唤醒等待者，严禁在回调内阻塞）。 |
| DEC-3 | **删除伪 COM，按外设族定义会话并发模型**：删除 `os_unknown`、16 字节接口 ID（IID）、`query_interface`、`OS_OPEN_CONFIG_OWNER` 和句柄引用计数池。**会话数量由外设族语义决定**：点对点独占外设（如 `UART`）最多打开一个会话；共享主控总线（如 `SPI`、`I2C`）天然支持多从机并发打开多个会话（各自携带片选、极性、频率，底层控制器按传输事务加互斥锁仲裁）。 |
| DEC-4 | **所有对外句柄都是带代际号的值类型**（例如 `typedef struct { uint32_t v; } os_uart;`）。槽位每次回收时代际号加一，旧句柄必定返回 `OS_NOT_FOUND`。 |
| DEC-5 | **设备路径统一放在 `/dev/typed/` 下**：别名是 `/dev/typed/<alias>`，物理设备是 `/dev/typed/<name>`。路径用于诊断、枚举和通用工具；应用主要通过别名符号打开设备。 |
| DEC-6 | **CSConfig 是唯一的 Host 工具**：同一个进程内完成设备树加载与校验、内核配置求解、C 代码与 DTB 生成。**完整保留现有的 `if (Symbols.X.Value)` 配置编写语法与 `AuthorCompiler/BranchBinder.cs` 编译转换机制**。SoC 和片外器件包只返回 `CValue` 数据，禁止拼接 C 代码字符串。CSConfig 的通用部分不得包含任何 NuttX 专有代码，以便独立开源（见 5.0）。 |
| DEC-7 | **一份固件只有一个 `board.cs` 作为定义**（称为“主板文件”），它同时描述主板硬件和固件级声明。不存在独立的 `product.cs`。其它使用同一份固件的板子，各自用一个“衍生板文件”描述硬件差异（见 5.2）。 |
| DEC-8 | **驱动收录规则**：主板文件中声明的设备所需的驱动**自动编入**固件；固件级声明中的 `AlsoSupport` 只列出**主板上没有用到、但要预留**的驱动。每个驱动对应一个 CSConfig 符号（如 `OS_SPI`、`W25QXX`），其取值**只由 `board.cs` 推导**，在 menuconfig 中只读并显示来源，不允许手工开关。 |
| DEC-9 | **驱动和 Provider 是链接期对象**。设备与驱动的绑定在启动时，通过生成的驱动表（compatible → 驱动对象指针）完成。 |
| DEC-10 | **配置结构体必须带类型**：驱动用 `OS_DRIVER(sym, cfg_type, probe)` 宏定义，配置类型名固定为 `<sym>_config_t`。DTB 解码表用 `offsetof`/`sizeof` 对照真实头文件生成。 |
| DEC-11 | **UART 接收极简 `open -> send / read -> close` 生命周期与三态分流（[ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)）**：不提供独立的接收启停或应用层模式切换接口；传输模式（`Poll` / `Irq` / `Dma`）由 `board.cs` 静态指定（允许收发独立配置）。当接收配置为 `Irq` 或 `Dma` 时，由固件静态池（`g_os_uart_rx_pool`）切分单一路 Cache-Line 对齐可缓存循环接收环，`os_uart_open` 自动启动后台接收，`os_uart_read` 在亚微秒自旋锁外按行 `Invalidate` 后单次拷入用户任意缓冲区；`ringBytes = 0` 用于纯发送端口或显式 `Poll` 接收端口（`Poll` 接收仅在 `os_uart_read` 调用期间现场开中断轮询寄存器，须在文档与工具链中明确告知开发者无后台蓄水池、离开 `read` 可能溢出丢字节及等待期占用当前线程 CPU 的物理约束）。 |
| DEC-12 | **全可缓存内存、内核全托管 DMA 与 `Poll / Irq / Dma` 安全契约（见 6.9 与 [ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)）**：全片保持标准可缓存内存布局，**不在链接脚本中强制划分 Non-Cacheable 专区**；传输模式（`Poll` / `Irq` / `Dma`）完全归属设备树 `board.cs`，内核外设族层统一托管模式分流、主控可达性核验（含 `BoardDefinition.ExternalMemoryWindows` 片外内存窗口）、显式 D-Cache `Clean` / `Invalidate` 及普通可缓存段内 `_Alignas(cache_line)` Bounce 分片中转，芯片适配层按显式 `poll` / `irq` / `dma` 槽位以控制面 HAL + 数据面 LL/HAL 对接原厂库；**严禁对未按 Cache Line 对齐的 RX 区域做 Invalidate；握手控制面及主控外设 `Dma` 模式下的极短微包允许直接走 `Poll` 快径，但大块 `Dma` 数据面在显式禁 Bounce 时严禁静默退化为轮询**。 |
| DEC-13 | **`.dtb` 采用 100% 纯标准 FDT（`0xd00dfeed`）格式，系统时钟与早期串口生成为固件编译期强类型 C `const` 结构体**。彻底删除定长前置二进制头与 `.dtb` 内的时钟参数；`Stage 0`（PLL 未配、Cache 未开、早期串口未亮）直接从 `typed_firmware.c` 中的编译期 C `const` 结构体配 PLL、开 MPU/Cache 并点亮早期轮询串口（零早期 Flash DTB 访问，绝不在早期盲区解析 FDT）；进入 `nx_bringup` 线程态后由 `os_platform_boot_partition` 完整校验外部 Flash 分区中的标准 FDT（魔数、长度、结构边界、根节点 `crc32`、`format-version` 与 `firmware-fingerprint`），校验或解码失败时自动回退至固件内嵌默认标准 FDT（`g_os_default_dtb`）；SD 卡只作为更新通道。 |
| DEC-14 | **别名**：对齐 Linux 设备树的 `aliases` 与 `chosen`。别名的名字和外设族在编译期固定（应用代码使用它们），别名指向哪个物理设备由 DTB 决定。 |
| DEC-15 | **配置的归属**：设备级参数（波特率、接收模式、缓冲区大小、是否使用 DMA）写在 `board.cs` 的设备声明上，随 DTB 下发；内核软件配置属于 CSConfig。`board.cs` 中禁止出现按配置名的分支（`ConfigName`）。 |
| DEC-16 | **全面消除裸 `void*` 类型擦除，串口接收直接拷入用户 `buf`**：字节缓冲区参数一律使用 `uint8_t *` / `const uint8_t *`；后端接口与事件监听器统一使用侵入式基类结构体指针（配合 `OS_CONTAINER_OF` 还原具体结构体），驱动与应用 C 代码零 `void*`。串口接收废除 `lease / view / release` 零拷贝租约三件套，统一由 `os_uart_read` 安全拷入用户的 `uint8_t *buf` 后交由用户自由处理。 |
| DEC-17 | **禁止为物理外设引入 POSIX VFS `poll`/`select` 及 `fd` 多路等待机制**。`/dev/console` 适配器保留上游所需的标准字符设备行为，是唯一的 VFS 字符设备例外；多事件源汇聚统一由零 VFS、零堆、强类型 $O(1)$ 侵入式 `os_waitset`（`<nuttx/typed/waitset.h>`、`<nuttx/typed/waitset_adapters.h>`、`drivers/typed/core/waitset.c`）提供。 |

---

## 3. 术语

| 术语 | 含义 |
|---|---|
| 主板文件 | 一份 `board.cs`。描述主板的硬件（含系统时钟方案 `Clock`），以及固件级声明（DTB 位置、预留驱动、容量、可选别名）。**一份固件对应一个主板文件** |
| 固件级声明 | 主板文件中的 `Firmware` 段：DTB 分区、`AlsoSupport` 预留驱动、容量上限的上调、只在部分板子上存在的可选别名 |
| 衍生板文件 | 另一块使用同一份固件的板子的描述。继承主板文件，只写设备拓扑、别名与控制台差异，共享主板的 `Firmware` 与 `Clock`。生成一份独立的纯标准 FDT（`.dtb`） |
| 默认 DTB | 由主板文件生成、内嵌在固件中的纯标准 FDT（`g_os_default_dtb`）。外部 Flash DTB 分区为空、校验失败或解码失败时使用 |
| 别名 | 应用面向的设备名字，如 `modbus`。对应 Linux 设备树的 `aliases`；控制台对应 `chosen` |
| 物理设备 | DTB 中的一个设备节点，如 `uart3`（USART3） |
| Provider | 全芯片共享的基础设施控制器：时钟（RCC）、引脚（GPIO）、中断（NVIC）、DMA |
| 外设族 | 一类外设的通用运行时和强类型 API（`os_family_kind` 完整目录共 26 个已落地外设族，外加非族基础设备标记 `OS_FAMILY_NONE`）：通信总线与网络 `OS_FAMILY_UART`/`OS_FAMILY_SPI`/`OS_FAMILY_I2C`/`OS_FAMILY_CAN`/`OS_FAMILY_ETH`、存储双轨 `OS_FAMILY_MTD`/`OS_FAMILY_BLOCK`、复合 USB 栈 `OS_FAMILY_USB_DEV`/`OS_FAMILY_USB_SERIAL`/`OS_FAMILY_USB_BULK`/`OS_FAMILY_USB_MSC`/`OS_FAMILY_USB_NET`、数字与模拟 I/O `OS_FAMILY_GPIO`/`OS_FAMILY_PWM`/`OS_FAMILY_TIMER`/`OS_FAMILY_ADC`/`OS_FAMILY_ADC_STREAM`/`OS_FAMILY_DAC`、人机与图形媒体 `OS_FAMILY_DISPLAY`/`OS_FAMILY_GFX2D`/`OS_FAMILY_JPEG`/`OS_FAMILY_INPUT`（共享跨族像素缓冲抽象 `os_surface` `<nuttx/typed/surface.h>`），以及系统设施 `OS_FAMILY_RTC`/`OS_FAMILY_WDT`/`OS_FAMILY_CRC`/`OS_FAMILY_RNG`；另配核心零 VFS 多路等待原语 `os_waitset`（`<nuttx/typed/waitset.h>`） |
| 族包 | Host 侧每个外设族对应的 C# 代码，负责族配置、存储需求和配置依赖推导 |
| `CValue` | Host 侧描述“C 常量初始化器”的带类型数据模型 |

---

## 4. 总体架构

```mermaid
flowchart TB
  subgraph Host["Host 构建期：CSConfig 单一工具（单进程）"]
    MB["主板文件 board.cs<br/>主板硬件 + 时钟方案 + 固件级声明"]
    DB["衍生板文件（可选，多份）"]
    SOC["SoC 包 Host 程序集<br/>芯片模型 + 节点数据"]
    DEV["片外器件包"]
    FAM["族包（NuttX 适配层）"]
    CG["CSConfig.Codegen"]
    CS["CSConfig.Config<br/>配置求解"]
    MB --> CG
    DB --> CG
    SOC --> CG
    DEV --> CG
    FAM --> CG
    MB -->|"芯片事实（ARCH_* 等）+ 驱动符号（OS_UART、OS_SPI、W25QXX ...）"| CS
  end
  CG -->|"驱动表 / 解码表 / 时钟与早期串口 C 结构体 / 静态池 / 别名表 / Flash 布局 / 默认 DTB"| FW["固件镜像（一份）"]
  CS -->|"config.h：决定编译哪些驱动"| FW
  CG -->|"每块板一份纯标准 FDT"| DTB["*.dtb 与烧录用 hex"]
  subgraph Boot["固件运行期"]
    S0["Stage 0：读取编译期 C 结构体<br/>配 PLL + 开 MPU/Cache + 点亮早期串口 + 注册 SoC 钩子"]
    NX["nx_start（drivers_initialize 注册早期 /dev/console）"]
    PB["标准框架 board_late_initialize → os_platform_boot_late：<br/>memory_init → os_platform_boot_partition（校验/回退标准 FDT + memory_sync + Stage 10..60 probe）→ console 交接 → early_retire → os_board_late_hook"]
    APP["应用任务：os_uart_open(OS_ALIAS_MODBUS) → read/send + 轻量事件回调"]
    S0 --> NX --> PB --> APP
  end
  FW --> Boot
  DTB --> Boot
```

---

## 5. Host 侧需求

### 5.0 CSConfig：统一的设备树与配置工具（可独立开源）

**CSConfig 是唯一的 Host 工具**。在同一个进程里依次完成：加载并校验设备树，求解配置，生成产物。设备树的结果直接作为配置求解的输入：例如主板文件选定了 STM32H723，就自动锁定 `ARCH=arm`、`ARCH_ARMV7M=y`、`ARCH_HAVE_FPU=y` 等事实，menuconfig 中不再显示 PowerPC、RISC-V 等无关架构的选项；主板上声明了串口、`AlsoSupport` 中列了 SPI 和 W25Qxx，就自动锁定 `OS_UART=y`、`OS_SPI=y`、`W25QXX=y`。

```text
CSConfig（单进程）
  1. 加载主板文件和所有衍生板文件（Roslyn，带缓存）
  2. 硬件校验（5.6），得到 IHardwareFacts = { 芯片事实符号, 驱动符号与其它配置依赖 }
  3. 把 IHardwareFacts 注入配置符号图 → 锁定事实和驱动符号（只读并显示来源）、隐藏无关分支
  4. 配置求解（menuconfig 交互，或 CLI 直接求解）
  5. 生成：config.h/.config、固件侧 C 代码、默认 DTB、每块衍生板的 DTB
```

**模块划分与开源边界**：

| 模块 | 目录 | 内容 | 是否属于开源的通用部分 |
|---|---|---|---|
| `CSConfig.Config` | `nuttx/tools/CSConfig/Config/`（含 `AuthorCompiler`） | 配置符号图、规则、求解器、`.csconfig` 存档、`if (Symbols.X.Value)` 作者 API 与 `BranchBinder` 编译转换；定义 `IHardwareFacts` 接口 | **是** |
| `CSConfig.Hardware` | `nuttx/tools/CSConfig/Hardware/` | 设备树通用契约（5.3）、`CValue`、`ValidationContext`、FDT 编解码、实现 `IHardwareFacts` 的推导逻辑 | **是** |
| `CSConfig.Codegen` | `nuttx/tools/CSConfig/Codegen/` | `CValue` → C、头文件收集、staging 与 Write-If-Changed | **是** |
| `CSConfig.Cli`、`CSConfig.Wpf` | `nuttx/tools/CSConfig/Cli/`、`Wpf/` | 命令行与 menuconfig（menuconfig 同时展示硬件视图：主板、衍生板、设备、别名，以及每个被锁定配置项的来源） | **是**，通过插件加载宿主适配层 |
| `CSConfig.NuttX` | `nuttx/tools/CSConfig/Hosts/NuttX/` | NuttX 宿主适配层：`config.h`/`.config` 导出（及上游 `sim` 遗留基线加载）、原生 JSON `.csconfig` 宿主规则、强类型驱动框架的族包（5.4）、驱动表/解码表/`os_device_desc`/别名表生成器、`hardware.cmake` | 否（随 NuttX 工作区维护） |
| `convert.py` | `nuttx/tools/CSConfig/Convert/` | 上游 Kconfig → `CSConfig.cs` 的同步转换 | 否（NuttX 专用） |

**依赖规则（必须用自动化检查保证）**：

1. `Config`、`Hardware`、`Codegen`、`Cli`、`Wpf` 中**不得出现任何 NuttX 专有的类型、符号名、路径或文件格式**。CI 用程序集引用检查加关键字扫描（如 `nuttx`、`os_device_desc`、`CONFIG_`）来保证。
2. `Config` 不依赖 `Hardware` 和 `Codegen`；它只定义 `IHardwareFacts` 接口，由 `Hardware` 实现。
3. `Codegen` 依赖 `Hardware`，不依赖 `Config`。
4. 只有 `Cli`/`Wpf` 这个编排层同时引用所有模块；宿主适配层通过插件接口（`IHostAdapter`）接入。
5. 芯片包、器件包、板包只能引用 `Hardware` 和宿主适配层公开的族包，不能引用 `Codegen`、`Config` 的内部类型。

### 5.1 主板文件 `board.cs`

**位置**：`modules/<Vendor>/boards/<board>/devicetree/board.cs`（沿用现有位置，例如 `modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs`）。

**写法示例**：

```csharp
public sealed class IcsH723Board : BoardDefinition
{
    public override IChip Chip => STM32H723ZGT6.Chip;

    public override ClockPlan Clock => new H723ClockPlan { HseCrystalHz = 8_000_000, Pll1M = 4, Pll1N = 275, Pll1P = 1, ... };

    // ===== 主板硬件：生成默认 DTB =====
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Uart("uart0", Chip.USART1, tx: Chip.PA9,  rx: Chip.PA10, dma: (Chip.DMA1.Stream0, Chip.DMA1.Stream1),
             line: Line(115200), rx_mode: UartRx.Raw(ringBytes: 512)),
        Uart("uart1", Chip.USART2, tx: Chip.PD5,  rx: Chip.PA3,
             line: Line(9600, Parity.Even), rx_mode: UartRx.Delimited(maxPacket: 256, packets: 4)),
    ];

    public override Aliases Aliases => [Alias.Required("debug", "uart0"), Alias.Required("modbus", "uart1")];
    public override Chosen Chosen => new() { Console = "uart0" };

    // ===== 固件级声明：只写“除主板设备隐含需要之外”的内容 =====
    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(address: 0x080E0000, size: 16 * 1024),

        // 主板上没有用到、但要预留的驱动。主板上已用到的驱动（这里是 UART）自动编入，不要重复写
        AlsoSupport =
        [
            Spi.Support(maxDevices: 2),
            W25qxx.Support(maxDevices: 1),
        ],

        // 仅用于主板上未绑定设备、但衍生板可能有的预留可选别名（主板已绑定的可选别名直接在 Aliases 写 Alias.Optional）
        OptionalAliases = [ ("storage", MtdFamily.Ref) ],

        // 可选：上调某个外设族的容量上限（默认等于主板实际用量）
        Capacity = [ UartFamily.Max(devices: 4, rxBytes: 4096) ],
    };
}
```

> **板包目录约定**：标准纯声明式板包位于 `modules/<Vendor>/boards/<board>/`，仅需 5 个核心文件——`module.json`（声明规范 `id`、`"kind": "board"` 及字符串数组 `depends`）、`devicetree/board.cs`（加可选 `devicetree/derived/*.cs`）、`configs/<profile>.csconfig`（原生 JSON `baseline`，如 `configs/nsh.csconfig`）、`native/scripts/flash.ld` 与 `native/include/board.h`；**零 `CMakeLists.txt`**，默认复用上游架构工具链。

**规则**：

| 编号 | 规则 |
|---|---|
| B1 | **驱动收录 = 主板设备隐含需要的驱动 ∪ `AlsoSupport`**。在 `AlsoSupport` 中重复列出主板已经用到的驱动，Host 给出警告。 |
| B2 | 每个驱动通过 `DriverRef` 声明自己对应的 CSConfig 符号（如 `OS_SPI`、`W25QXX`）及其依赖的族符号。作者不需要手写任何配置符号名。 |
| B3 | **容量上限**：每个外设族的上限默认等于“主板实际用量”与 `AlsoSupport` 中声明量之和；`Capacity` 只用于再上调。容量决定固件中静态池的大小。 |
| B4 | **别名**：主板 `Aliases`（`Alias.Required` 必选、`Alias.Optional` 可选，由目标设备自动推导 `FamilyRef`）和 `Firmware.OptionalAliases`（仅用于主板未绑定设备的预留可选别名）共同构成固件的别名清单，名字和外设族在编译期固定。主板 `Alias.Required` 对所有衍生板都是**必需**的；`Alias.Optional` 与 `OptionalAliases` 中的别名衍生板可以不提供。 |
| B5 | 禁止出现：`ConfigName` 判断、会话或请求数量、任何 C 代码字符串。 |
| B6 | 只有一个主板文件时，固件只有默认 DTB 一份设备描述，不需要任何其它文件。 |

### 5.2 衍生板文件（可选）

当另一块板子要使用**同一份固件**时，为它写一个衍生板文件：

**位置**：`modules/<Vendor>/boards/<board>/devicetree/derived/<name>.cs`。

```csharp
public sealed class IcsH723BoardB : DerivedBoard<IcsH723Board>
{
    // Modbus 改接到 USART3；新增 SPI1 + W25Q
    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        Uart("uart3", Chip.USART3, tx: Chip.PB10, rx: Chip.PB11, line: Line(9600, Parity.Even), rx_mode: UartRx.Delimited(256, 4)),
        Spi("spi1", Chip.SPI1, sck: Chip.PA5, miso: Chip.PA6, mosi: Chip.PA7),
        W25qxx("flash0", parent: "spi1", cs: Chip.PB6, maxHz: 50_000_000),
    ];
    public override Aliases Aliases => [Alias.Bind("debug", "uart0"), Alias.Bind("modbus", "uart3"), Alias.Bind("storage", "flash0")];
}
```

- 衍生板文件**只能修改设备拓扑、别名与 `Chosen`**；**不能修改固件级声明 `Firmware` 或系统时钟方案 `Clock`**（二者由主板文件定义并密封继承，跨板共享的外设时钟源复用在 Host 构建期统一校验）。
- 每个衍生板文件生成一份独立的纯标准 FDT（`<board>.dtb`）。

### 5.3 C# 契约（`nuttx/tools/CSConfig/Hardware/`）

必须实现以下通用契约（供芯片包、片外器件包、板包与代码生成器共同使用）：

```csharp
namespace CSConfig.Hardware;

public sealed record CType(string Name, string Header);

// 只描述 C 常量初始化器，种类封闭（禁止增加表达式、函数调用、强转或原样代码片段）
public abstract record CValue;
public sealed record CInt(ulong Value, CIntKind Kind = CIntKind.U32) : CValue;
public sealed record CBool(bool Value) : CValue;
public sealed record CStr(string Value) : CValue;
public sealed record CIdent(string Name, string? Header = null) : CValue;        // 枚举或官方头文件宏常量
public sealed record CStruct(CType Type, IReadOnlyList<CField> Fields) : CValue; // 输出指定成员初始化器
public sealed record CField(string Name, CValue Value);
public sealed record CArray(CType Element, IReadOnlyList<CValue> Items, string? CountField = null) : CValue; // 可选 NuttX 无关 CountField：发射 os_dtb_field_desc.count_field_idx_plus1 供 DTB 索引数组解码校验
public sealed record CNull : CValue;
public sealed record CRefNode(IDeviceNode Node) : CValue;
public sealed record CRefProvider(IProviderNode Provider) : CValue;
public sealed record CRefStorage(StorageRequest Storage) : CValue;

public sealed record DriverRef(
    string Symbol,          // C 驱动对象符号（如 "stm32h7_uart_driver"），配置类型固定为 <Symbol>_config_t
    string Compatible,      // DTB compatible 字符串（如 "st,stm32h7-uart"）
    string Header,          // 声明驱动对象与配置结构体的头文件
    string ConfigSymbol,    // 对应的无提示 CSConfig 符号（如 "STM32H7_UART" 或 "W25QXX"）
    FamilyRef Family);

public sealed record FamilyRef(
    string Name,            // "uart"、"spi"、"mtd" ...
    string ConfigSymbol,    // 族级 CSConfig 符号（如 "OS_UART"）
    CType DeviceType,       // 族运行期对象类型（如 os_uart_dev）
    CType FamilyConfigType, // 族配置结构体类型
    string PublicHeader,
    string StorageHeader);  // 仅生成物可 include

public enum ResourceKind { Clock, Pin, Irq, Dma }
public interface IPin { string Name { get; } }   // 芯片无关的引脚标记接口，供片外器件节点引用片选/中断脚

public interface IProviderNode
{
    string Symbol { get; }  // C Provider 对象符号（如 "stm32h7_rcc"），配置类型固定为 <Symbol>_config_t
    string Header { get; }
    ResourceKind Kind { get; }
}

public sealed record ResourceKey(string Domain, string Key);  // ("pin","PA9")、("dma-stream","DMA1.S0") ...
public sealed record ResourceUse(IProviderNode Provider, CValue Config, IReadOnlyList<ResourceKey> Claims);
public sealed record StorageRequest(string Name, uint Bytes, uint Align, string? MemoryDomain = null);
public sealed record SourceRef(string File, string Member);

public interface IDeviceNode
{
    string Name { get; }
    IDeviceNode? Parent { get; }
    FamilyRef Family { get; }
    DriverRef Driver { get; }
    SourceRef Source { get; }
    InitLevel Level { get; }

    IEnumerable<ResourceUse> Resources { get; }
    CValue HwConfig { get; }
    CValue FamilyConfig { get; }
    IEnumerable<StorageRequest> Storage { get; }
    void Validate(ValidationContext ctx);
}
```

同时提供 `BoardDefinition`（5.1）、`DerivedBoard<T>`（5.2）、`FirmwareDecl`、`Aliases`、`Chosen`、`IPlatform`（某块板展开后的完整硬件：设备、Provider、多主控内存窗口、时钟方案）以及统一的资源冲突与报错上下文 `ValidationContext`。

**禁止**在通用契约中出现任何芯片、架构或外设族特有的类型或字符串（例如 `DmaSelection(Controller, Stream)`、`CmsisPartDefine`、`"dma"/"irq"` 字符串、`IEarlyConsoleNode`）。芯片身份信息只能以不透明的键值对出现在 `Identity` 中。

### 5.4 族包（`nuttx/tools/CSConfig/Hosts/NuttX/Families/`）

每个外设族一个族包，提供：

- `FamilyRef` 和族符号（如 `OS_UART`）；
- 节点基类（如 `UartNodeBase`）：根据设备级参数计算 `FamilyConfig`、`StorageRequest`；
- `Support(...)`（供 `AlsoSupport` 使用）和 `Max(...)`（供 `Capacity` 使用）；
- 容量汇总与子集检查：判断某块板申请的量是否超过固件容量上限。

### 5.5 代码生成（`nuttx/tools/CSConfig/Codegen/` 通用部分 + `Hosts/NuttX/` 中的 NuttX 专有生成器）

> 通用部分只负责把 `CValue` 写成 C、收集头文件、FDT 编码、staging 与 Write-If-Changed；驱动表、解码表、`os_device_desc`、别名表等**强类型驱动框架专有的输出格式**由 NuttX 适配层基于通用部分实现。

**固件侧输出**（编进固件）：

| 文件 | 内容 |
|---|---|
| `typed_firmware.c` | 驱动表（只含已收录的驱动）、Provider 表、每种配置结构体的 DTB 解码表、系统时钟与可选早期轮询串口的强类型 `const` C 结构体（如 `g_stm32h7_clock_config`、`g_stm32h7_early_uart_config`）、HAL 常量 `_Static_assert`、各族静态池（设备描述符、配置结构体、族运行期对象、缓冲区，按容量上限分配）、别名表、内嵌默认标准 FDT 字节数组 `g_os_default_dtb` |
| `devices.h` | 别名符号：`extern const os_uart_alias g_os_alias_modbus; #define OS_ALIAS_MODBUS (&g_os_alias_modbus)` |
| `firmware_layout.ld` | 由 `Firmware.Dtb` 生成的 MEMORY/符号片段，被板级链接脚本 include；必须保证固件区和 DTB 分区不重叠 |
| `hardware.cmake` | `Identity` 键值、板名、固件指纹 |
| `firmware_fingerprint.h` | 固件指纹：由固件级声明与主板编译期时钟配置（收录的驱动、容量上限、别名清单、系统时钟配置、DTB 格式版本）计算得出 |

**DTB 输出**（默认 DTB 和每块衍生板各一份）：

| 文件 | 内容 |
|---|---|
| `<board>.dtb` | **100% 纯标准 FDT（`0xd00dfeed`）**：字节偏移 `0` 即为标准大端 FDT 头，根节点 `/` 含 `format-version`、整包 IEEE `crc32`、`firmware-fingerprint` 等契约属性，子节点包含 `memory-windows`、`chosen`、`aliases`、`providers` 与 `devices`；**绝不含定长前置二进制头，也不含 PLL/系统时钟树参数** |
| `<board>-dtb.hex` | 按 DTB 分区地址生成的烧录文件 |

**生成规则**：

- 输出必须稳定：输入相同时输出逐字节相同。排序规则是“层级，然后父先子后，然后名字”。
- 所有输出都要先写到 staging 目录，逐字节比较后只替换有变化的文件（沿用现有的 Write-If-Changed 机制）。
- `CStruct` 一律输出为指定成员初始化器；`CValue` 中不允许出现表达式、函数调用、类型转换。
- 生成物中**禁止**出现任何函数体。转接函数只能由 C 头文件中的宏产生。

### 5.6 Host 校验

所有校验**只在 Host 执行一次**，错误格式统一为 `<文件>:<成员> OSCFG_<类别>: <描述>`。必须覆盖：

1. 芯片层：引脚是否引出、AF 是否支持、PLL/VCO/总线频率是否在范围内、波特率误差 ≤ 2%、NVIC 优先级在内核允许的范围内（8..15）；
2. 资源冲突：引脚、外设实例、DMA stream/通道、IRQ 线，通过 `ResourceKey` 统一登记；
3. 拓扑：节点名唯一且是合法的 C 标识符片段、父节点存在且不成环；别名指向的节点存在且外设族匹配；
4. **衍生板与固件的匹配**（对每个衍生板文件）：禁止遮蔽或修改 `Firmware` 与 `Clock`；跨主板与衍生板共享的外设时钟源复用无冲突（否则报 `OSCFG_CLOCK_CONFLICT`）；用到的驱动都已收录（`board-b.cs: flash0 需要驱动 W25QXX，但主板文件 IcsH723Board 没有收录它，请加入 Firmware.AlsoSupport`）；各族用量不超过容量上限；主板上的每个别名都已提供；可选 `chosen.console` 若设置则必须指向已声明的 UART 节点；
5. DTB 大小不超过分区大小。

### 5.7 配置求解、包清单与统一构建（`CSConfig.Config`、`ProjectInit` 与 NuttX 适配层）

- 配置求解负责**内核软件配置**，由 NuttX 适配层输出 `config.h` 和 `.config`。`config.h` 中的驱动符号决定 CMake 编译哪些驱动源文件。
- 设备树向配置求解注入的内容（通过 `IHardwareFacts`）只有两类：
  - 芯片的客观事实：`ARCH_*`、`*_HAVE_*`、频率、Flash/RAM 边界；
  - 驱动与外设族符号：按 DEC-8 推导（如 `OS_UART`、`OS_SPI`、`W25QXX`），以及它们的依赖（如 `OS_DMA`）。
- 被注入的符号在 menuconfig 中只读，并显示来源（例如“`board.cs: Firmware.AlsoSupport[1]`”）；依赖其它架构的菜单分支自动隐藏。设备树绝不锁死编译 ABI、勘误开关和硬件单元启用策略。
- 驱动符号必须在驱动所在目录的 `CSConfig.cs` 中声明为**无提示（promptless）**的布尔符号：框架和外设族在 `nuttx/drivers/typed/**/CSConfig.cs`，芯片驱动在芯片包中，片外器件驱动在器件包中。驱动自己的调优选项（如调试开关）可以是普通的可编辑选项，只在驱动被收录时显示。
- **原生 JSON `.csconfig` 配置统一**：自研板级默认基线统一使用扁平路径 `configs/<profile>.csconfig`（如 `configs/nsh.csconfig`，`kind: "baseline"`），用户产品覆盖文件为 `build/product.csconfig`（`kind: "product"`，其 `project` 对象与 `csconfig-project.json` 100% 同构）；二者均采用原生 JSON 值类型（`true`/`false`/整数/字符串，无 Kconfig `"y"`/`"n"` 字符串，无内嵌全量求值快照），完整诊断快照分离至临时构建产物 `build/config-snapshot.json`。宿主 OS 符号与硬件锁定符号禁止写入板级基线；`APPS_DIR` 已由 `product-scope.json` 在 `convert.py --sync-upstream` 源头剔除。
- **包清单与模块元数据统一**：
  - `csconfig-package.json` 为纯目录索引（`id`、`kind`、`version`、可选 `displayName`、`modules` 相对目录路径数组），模块版本直接继承所属包版本；
  - `module.json` 极简自包含：规范发布者命名空间 `id`（`<PackageId>.<slug>`，如 `ST.stm32h7`、`Memory.w25qxx`、`ICS.stm32h723zg`）、`kind`（`soc`/`board`/`driver`/`service`）与字符串数组 `depends`；路径遵循零配置目录约定（`host/` 由 `BoardTreeLoader` 直接 Roslyn 编译，片外驱动根部仅 3 行 `CMakeLists.txt` 调用 `nuttx_add_driver()`，纯声明式板包 0 `CMakeLists.txt` 并默认复用上游架构工具链）；
  - 便携工程与 Monorepo 共用 `project.py resolve` → `csconfig-inputs.json` 与 `nuttx/cmake/nuttx_module_sdk.cmake`（`nuttx_add_firmware()` / `csconfig_project()`），无手写 CMake 打包样板。
- **完整保留**现有的 `if (Symbols.X.Value)` 编写语法、`AuthorCompiler/BranchBinder.cs` 编译转换机制以及全仓已有的 `CSConfig.cs` 文件，禁止在配置语法上推倒重来。
- **只保留一种工作区格式**，删除双轨格式和“重定位校验”分支。
- 删除 `ics-stm32h723zg` 的 `typed-base`/`typed-dma` 两个按配置名区分的配置；是否使用 DMA 改为设备声明上的参数。

### 5.8 构建命令

实施完成后，Monorepo 与独立便携工程均支持以下命令：

```powershell
# 1. Monorepo 根工程（-DBOARD 支持简写 ics-stm32h723zg 或规范 ID ICS.stm32h723zg）
cmake -S . -B build -G Ninja -DBOARD=ics-stm32h723zg   # 配置（不依赖交叉编译器）
cmake --build build -t menuconfig                        # 编辑内核软件配置（写入 build/csconfig/product.csconfig）
cmake --build build -t dtb                               # 生成默认 DTB 与所有衍生板 DTB：build/dtb/<board>.dtb 和 -dtb.hex
cmake --build build -t config-header                     # 导出 config.h / .config 与 build/csconfig/config-snapshot.json
cmake --build build                                      # 同步生成物并编译固件（含内嵌默认 DTB）

# 2. 独立便携工程（跨机器/树外目录，零 SQLite 泄漏）
python -B nuttx/tools/CSConfig/ProjectInit/project.py register nuttx apps modules/ST modules/Memory modules/Network modules/ICS
python -B nuttx/tools/CSConfig/ProjectInit/project.py init <product-dir> --kernel NuttX-ICS@1.0.0 --apps NuttX-Apps@1.0.0 --board ICS.stm32h723zg --config nsh
cmake -S <product-dir> -B <product-dir>/build -G Ninja
cmake --build <product-dir>/build                        # 直接编译完整固件（也支持 menuconfig / dtb / config-header）

# 3. 检视与维护 CLI（路径记录在 build/csconfig-host.txt）
$hostCli = (Get-Content build/csconfig-host.txt -Raw).Trim()
& $hostCli --host nuttx decode-dtb build/dtb/<board>.dtb # 把标准 FDT 解码成 JSON 供检视
& $hostCli --host nuttx save-baseline --workspace build/csconfig  # 导出最小确定性原生 JSON 基线
```

---

## 6. 固件侧需求

### 6.1 公开头文件（`nuttx/include/nuttx/typed/`）

最终的公开头文件集合：

| 头文件 | 内容 |
|---|---|
| `types.h` | `os_result`、`os_deadline`、`os_family_kind`（含 `OS_FAMILY_BLOCK`）、通用错误码（含 `OS_NO_MEDIA`、`OS_MEDIA_CHANGED`）、类型安全侵入式还原宏 `OS_CONTAINER_OF(ptr, type, member)` |
| `driver.h` | `os_driver`、`OS_DRIVER(...)` 宏 |
| `provider.h` | 四类 Provider 对象和 `OS_*_PROVIDER(...)` 宏、`os_resource` |
| `platform.h` | 标准 FDT（`0xd00dfeed`）校验、`os_device_desc`、`os_storage_pool_desc`（含跨族正交隔离字段 `family`）、`os_platform_boot` / `os_platform_boot_partition` / `os_platform_boot_late`、芯片无关生命周期钩子与弱钩子 `os_board_late_hook`、设备信息查询与枚举 |
| `dma.h` | 内存窗口、DMA 映射与 Cache Line 对齐辅助原语 |
| `console.h` | 早期控制台到线程态 `/dev/console` 的平滑交接钩子 |
| `uart.h` / `backend/uart.h` / `backend/uart_storage.h` | UART 应用 API（6.5）、三态侵入式后端契约（6.6）与仅生成物/族运行时可见的 `os_uart_dev` |
| `spi.h` / `backend/spi.h` / `backend/spi_storage.h` | 多从机 SPI 应用 API、三态侵入式后端契约与仅生成物/族运行时可见的 `os_spi_dev` |
| `mtd.h` / `backend/mtd.h` / `backend/mtd_storage.h` | 无内部 FTL 的裸 NOR/NAND Flash 存储族（如 `W25Qxx`）应用 API、后端契约与 `os_mtd_dev` |
| `block.h` / `backend/block.h` / `backend/block_storage.h` | 自带内部 FTL 的托管块存储族（`OS_FAMILY_BLOCK`：SD/microSD/eMMC）强类型会话 API、扇区 Bounce/热插拔/排空中止屏障（`clear_abort`）/带截止时间按需总线探测（`probe_media(..., allow_bus_xfer, deadline, ...)`）/VFS 互斥后端契约与 `os_block_dev` |
| `backend/sdmmc.h` | 芯片无关的 SD v2.0 / eMMC v4.51/v5.1 协议核契约（`CONFIG_OS_SDMMC`：`os_sdmmc_slot`、`os_sdmmc_slot_caps.has_card_detect_irq`、`os_sdmmc_hc_backend_ops` 与 ISR 回调） |
| `backend/sync.h` | 内核外设族/协议核与树外芯片驱动专用的基于 `<nuttx/semaphore.h>` 的信号量截止期等待与排空辅助头（`os_typed_sem_wait_deadline`、`os_typed_sem_drain`，不含互斥锁或自旋锁封装；公开应用头 `nuttx/include/nuttx/typed/*.h` 严禁包含） |

**必须删除**：`device.h` 中的 `os_unknown*`、`os_device_open/close`、`os_interface_id`；`request.h` 整个文件；`init.h` 中的 `.os_driver_reg` 相关内容（`OS_SYS_INIT` 是否保留由实施者决定，如果保留，同一级别内的顺序必须是确定的全序）。

所有模式和选项参数必须使用 C `enum` 类型，不得使用 `uint32_t` 加 `#define`。

### 6.2 驱动与 Provider 的定义方式

```c
/* 驱动 */
OS_DRIVER(stm32h7_uart_driver, struct stm32h7_uart_hw_config, stm32h7_uart_probe);
static os_result stm32h7_uart_probe(const os_device_desc *dev, const struct stm32h7_uart_hw_config *cfg);

/* Provider */
OS_CLOCK_PROVIDER(stm32h7_rcc, struct stm32h7_clock_cfg, rcc_enable, rcc_disable);
```

- 每个驱动源文件只在其 CSConfig 符号为 `y` 时参与编译。
- 删除 `os_*_provider_register`、`g_providers[]`、Provider 魔数 ID（100–103）及 stage 20 的注册条目。
- DMA 是第四种资源（`OS_RESOURCE_DMA`），在 boot 时统一预留和检查冲突。DMA 中断必须通过 IRQ Provider 挂接。

### 6.3 Stage 0：编译期强类型 C 结构体早期初始化（零早期 DTB 访问）

在 `__start` 中、进入 `nx_start()` **之前**执行（此时运行在复位默认时钟上、早期串口尚未亮起，**严禁在此阶段访问或解析外部 Flash DTB**）：

```text
直接读取 typed_firmware.c 中生成的强类型 const C 结构体（如 &g_stm32h7_clock_config）
  → 供电握手与 VOS 切换 → 清零 .bss / 拷贝 .data → 配置 PLL 与总线分频 → 开启 MPU 背景保护表、ITCM/DTCM 与 I/D-Cache
  → 若 g_stm32h7_early_uart_config.enabled 为真，登记 GPIO 引脚并点亮早期轮询串口 up_putc
  → 向平台框架注册芯片无关生命周期钩子（memory_init 与 early_retire）→ 进入 nx_start()
```

- Stage 0 代码极简（纯编译期强类型 `const` C 结构体直读，无 `DT_` 宏，无堆分配，零 FDT 解析）。
- 一旦早期控制台点亮，后续线程态 `os_platform_boot_late` / `os_platform_boot_partition` / `os_platform_boot` 中标准 FDT 校验、回退或节点解码的任何诊断都必须通过早期控制台清晰打印出来。

### 6.4 标准化平台启动流水线 `board_late_initialize`、`os_platform_boot_late` 与 `os_platform_boot_partition`

标准单板包不包含任何手写板级 `.c` 启动胶水；`board_late_initialize()` 由 `nuttx/drivers/typed/platform/boot.c` 芯片无关地统一实现，并严格遵循以下因果初始化顺序（`os_platform_boot_late`）：

```text
os_platform_boot_late(partition_blob, partition_bytes, desc):
  1. SoC 内存拓扑与 MPU/Cache 实况初始化（memory_init 钩子，严格先于任何设备 probe）：
     核验编译期内存窗口与硬件 SCB/MPU 策略，就绪 os_dma_* 多域拓扑与对齐 Bounce 池，注册 memory_sync 钩子
  2. os_platform_boot_partition(partition_blob, partition_bytes, desc)：
     调用 os_dtb_check 校验外部 Flash 分区中的纯标准 FDT（0xd00dfeed）：
        FDT 魔数正确 && totalsize ≤ partition_bytes && 结构块/字符串块边界合法且无重叠
        && 根节点 "/" 的整包 crc32 匹配 && format-version 受支持 && firmware-fingerprint == 本固件指纹
     若外部 Flash 分区未烧录（全 0xFF）、校验失败、首次解码失败或外部 DTB 的 /memory-windows 实况核验失败：
        自动回退至固件内嵌默认标准 FDT（desc->default_dtb），置 OS_BOOT_FLAG_FALLBACK_DTB
        （若因固件指纹不匹配回退，同时置 OS_BOOT_FLAG_FINGERPRINT_MISMATCH）
     对选定的有效标准 FDT 执行 os_platform_boot(blob, blob_len, desc)：
        解码 DTB 中所有设备节点与 /memory-windows → 填入静态池中的配置结构体和 os_device_desc（位于 RAM）
           每个字段都通过生成的解码表写入：校验字段名、kind、长度、取值范围
           compatible → 在生成的驱动表中查找驱动对象；找不到（该驱动未收录）→ 失败
           phandle → 解析为父设备指针或 Provider 对象指针；数量超过静态池 → 失败
        对解码得到的 memory_windows 执行实时 SCB/MPU 同步（memory_sync 钩子，严格先于 Stage 10..60 probe）
        解析别名：主板上的必需别名缺失 → 失败；外设族不匹配 → 失败；可选别名缺失 → 记为未绑定
        按 Stage 10 → 20 → 30 → 40 → 50（procfs 挂载）→ 60 及同级父先子后的拓扑顺序 probe：
           启用资源（时钟、引脚、DMA 预留）→ driver->probe(dev, typed_cfg)
           跨全部 6 级保持 DMA 预留以拦截跨设备通道冲突，随后统一释放会话型外设的启动期 DMA 预留
           会话型设备在 probe 后停掉时钟、屏蔽 IRQ（chosen.console 保持 +1 启动时钟引用直至控制台交接）
           probe 失败：撤销本设备已启用的全部资源；设备标记为 FAILED
        任何必需别名或 chosen.console 在硬件 probe 阶段失败 → 严禁回退默认 DTB，直接返回启动失败（PANIC 并输出原因）
  3. 线程态控制台平滑交接（os_console_late_initialize，位于 Stage 30 UART probe 之后、退役早期串口之前）：
     打开 /dev/typed/<console> 会话并释放启动期保持的 +1 控制台时钟引用（1 → 2 → 1 无毛刺过渡）；
     若启动或交接任一步骤失败，确定性释放启动期控制台时钟引用后触发 PANIC()
  4. 退役未认领的 Stage 0 早期资源（early_retire 钩子，如 stm32h7_early_uart_retire_unclaimed）：
     若衍生板切换了控制台串口或禁用了控制台，安全释放 Stage 0 未被认领的早期串口引脚与总线时钟
  5. 输出 [TYPED-BOOT] 启动诊断横幅，并调用可选弱扩展钩子 os_board_late_hook()（标准板默认返回 OS_RESULT_OK）
```

- **DTB 是不可信输入**：上面所有检查都必须在固件中执行，不能因为 Host 已经检查过就省略。
- 全部持久设备描述符、配置结构体与族静态存储池均由编译期静态 arena/静态池承载，启动期 DTB 解码器允许使用有界、纯元数据的临时堆缓冲（`os_typed_zalloc`，解码退出前立即释放，与 [PRODUCT-ARCHITECTURE.md](PRODUCT-ARCHITECTURE.md) 第 5 章第 9 条一致）；解码器必须可以在 Host 上编译，用于单元测试和模糊测试（见 8.1）。

### 6.5 UART 应用 API（`uart.h`）

```c
typedef struct { uint32_t v; } os_uart;          /* 会话句柄（带代际号的值类型） */
typedef struct os_uart_alias os_uart_alias;      /* 别名（静态对象，应用只能取地址） */

typedef enum { OS_UART_PARITY_NONE, OS_UART_PARITY_EVEN, OS_UART_PARITY_ODD } os_uart_parity;
typedef struct { uint32_t baudrate; uint8_t data_bits; os_uart_parity parity; uint8_t stop_half_bits; } os_uart_line;

typedef enum {
  OS_UART_RX_ERROR    = 1u << 0,   /* 本次数据前/中曾发生奇偶、帧或噪声错误 */
  OS_UART_RX_DROPPED  = 1u << 1,   /* 本次读取前曾因环形缓冲满或超长包丢弃数据，见 dropped_bytes */
  OS_UART_RX_IDLE_END = 1u << 2,   /* 本段数据以线路空闲（IDLE）自然结束 */
  OS_UART_RX_PACKET   = 1u << 3,   /* 分隔符模式下的一个完整包 */
} os_uart_rx_flags;

typedef struct {
  uint32_t bytes_read;             /* 实际拷入用户 buf 的字节数 */
  uint32_t flags;                  /* os_uart_rx_flags 组合 */
  uint32_t dropped_bytes;          /* 距上次读取之间丢失的字节数 */
} os_uart_rx_info;

/* 轻量底层事件通知（侵入式基类，无 void*，供上层任务发信号量或 console 唤醒使用） */
typedef enum {
  OS_UART_EV_RX_READY = 1u << 0,   /* 有新数据或完整包可读 */
  OS_UART_EV_TX_DONE  = 1u << 1,   /* 发送硬件移位完成 */
  OS_UART_EV_ERROR    = 1u << 2,   /* 线路错误或缓冲区溢出 */
} os_uart_event_mask;

typedef struct os_uart_listener {
  void (*on_event)(struct os_uart_listener *self, uint32_t events);
} os_uart_listener;

os_result os_uart_open(const os_uart_alias *alias, os_uart *out);  /* 可选别名未绑定时返回 OS_NOT_FOUND */
os_result os_uart_open_path(const char *path, os_uart *out);       /* "/dev/typed/..."，供通用工具和诊断使用 */
os_result os_uart_close(os_uart uart, os_deadline deadline);
os_result os_uart_configure(os_uart uart, const os_uart_line *line);
os_result os_uart_set_listener(os_uart uart, os_uart_listener *listener, uint32_t event_mask); /* 传 NULL 注销 */
os_result os_uart_send(os_uart uart, const uint8_t *buf, uint32_t len, os_deadline deadline, uint32_t *sent);
os_result os_uart_drain(os_uart uart, os_deadline deadline);
os_result os_uart_read(os_uart uart, uint8_t *buf, uint32_t cap, os_deadline deadline, os_uart_rx_info *out);
os_result os_uart_abort(os_uart uart);                             /* 中止其它任务中阻塞的 send/read/drain */
os_result os_uart_get_state(os_uart uart, os_uart_state *out);     /* 实际波特率、累计错误、累计丢失字节等 */
```

**语义要求**：

| 编号 | 要求 |
|---|---|
| U1 | UART 为点对点独占外设，同一物理串口最多打开一个会话；重复 open 返回 `OS_BUSY`。（注：SPI/I2C 等共享总线外设按 DEC-3 支持多从机多会话。） |
| U2 | **并发规则**：同一个会话上，允许一个任务在 `read` 的同时另一个任务在 `send`；多个任务同时 `send` 时按到达顺序串行执行；同时 `read` 时后到者返回 `OS_BUSY`。 |
| U3 | 所有阻塞调用都遵守 `deadline`。`OS_DEADLINE_IMMEDIATE` 表示非阻塞立即返回（无数据时返回 `OS_TIMEOUT` 且 `bytes_read = 0`）。 |
| U4 | `send` 超时：停止发送，等待硬件安静下来（有界等待），返回 `OS_TIMEOUT`，并在 `*sent` 中给出已经上线的字节数。参数统一使用 `const uint8_t *buf`，禁止 `void *`。 |
| U5 | `os_uart_abort`：让所有阻塞中的调用在有界时间内返回 `OS_CANCELLED`；之后会话仍然可以继续使用。 |
| U6 | `close`：先执行 abort 语义，等待所有阻塞调用及正在执行的 `listener->on_event` 退出，停止硬件，释放 DMA，停掉时钟；关闭后句柄代际号失效。 |
| U7 | **单内核循环环自动接收 + 锁外拷入用户 `buf`（废除 `lease / view / release` 与独立接收启停，见 [ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)）**：每个 `Irq` / `Dma` 接收端口拥有来自静态池 `g_os_uart_rx_pool` 的 32B 对齐可缓存循环环（`rx_ring_bytes > 0`），`os_uart_open`（及 `os_uart_configure` 重配后）自动执行一次 `CleanInvalidate` 并启动循环 DMA 或中断接收；`UartRx.Disabled`（`OS_UART_RX_DISABLED`）纯发送端口在 `os_uart_read` 时返回 `OS_UNSUPPORTED`；`Poll` 接收端口（`OS_TRANSPORT_POLL`）不分配后台环（`rx_ring_bytes == 0`），仅在 `os_uart_read` 调用期间经 `rx_poll` 现场轮询寄存器。运行期 CPU 对 `rx_ring` 只读不写；`os_uart_read` 在自旋锁外按行 `Invalidate`、扫描分隔符、单次 `memcpy` 入用户 `buf`（7-bit 数据位在用户 `buf` 上执行 `& 0x7Fu` 掩码），并通过 `rx_overrun_seq` 序列号检测拷出期间的环满覆盖自动重试，记录 `OS_UART_RX_DROPPED` 与准确 `dropped_bytes`。 |
| U8 | **分隔符模式接收**：在调用者 `os_uart_read` 中扫描环形缓冲（或 `Poll` 流）直至遇到分隔符（`CR`/`LF`/`CRLF`），将完整一包直接拷入用户 `buf` 并置 `OS_UART_RX_PACKET`（无需额外的静态包池 `packet_bytes`）。若单包长度超过 `cap`（或 `max_packet_bytes`），丢弃该超长包直至下一个分隔符并报告 `OS_UART_RX_DROPPED`。 |
| U9 | **轻量事件通知 `os_uart_listener`**：上层可将 `os_uart_listener` 嵌入自有结构体（在 `on_event` 内用 `OS_CONTAINER_OF` 取回上下文，零 `void*`）。`on_event` 在中断或底层唤醒上下文直接调用，**严禁在回调内执行阻塞等待或重型业务**（只允许发信号量、写非阻塞队列、置原子标志或调用 `poll_notify`）。 |
| U10 | 不使用任何框架后台线程，也不使用 NuttX 工作队列（HPWORK/LPWORK）推进数据路径。 |

### 6.6 UART backend 契约（`backend/uart.h`）

```c
typedef struct os_uart_port os_uart_port;       /* 由族层提供，backend 通过 dev->runtime 获取 */
typedef struct os_uart_backend os_uart_backend; /* 侵入式基类：具体芯片驱动将其嵌入自身结构体，用 OS_CONTAINER_OF 还原，零 void* */

typedef struct os_uart_backend_ops {
  os_result (*configure)(os_uart_backend *hw, const os_uart_line *line, os_uart_line *actual);
  os_result (*tx_poll)(os_uart_backend *hw, const uint8_t *buf, uint32_t len,
                       os_deadline deadline, const volatile bool *abort_flag, uint32_t *out_sent);
  os_result (*tx_irq)(os_uart_backend *hw, const uint8_t *buf, uint32_t len);
  os_result (*tx_dma)(os_uart_backend *hw, uintptr_t safe_dma_addr, uint32_t len, bool is_last_chunk);
  uint32_t  (*tx_abort)(os_uart_backend *hw);                                       /* 同步停止，返回已发送字节数 */
  os_result (*rx_poll)(os_uart_backend *hw, uint8_t *buf, uint32_t cap,
                       os_deadline deadline, const volatile bool *abort_flag, os_uart_rx_info *out);
  os_result (*rx_start_irq)(os_uart_backend *hw);                                   /* RXFT+IDLE 或 RXNE 中断经 rx_push 喂入环 */
  os_result (*rx_start_dma)(os_uart_backend *hw, uintptr_t ring_dma_addr, uint32_t ring_bytes);
  uint32_t  (*rx_write_index)(os_uart_backend *hw);                                 /* 循环 DMA 当前写位置（NDTR 换算） */
  os_result (*rx_stop)(os_uart_backend *hw);
  os_result (*shutdown)(os_uart_backend *hw);
} os_uart_backend_ops;

struct os_uart_backend {
  const os_uart_backend_ops *ops;
  os_uart_port *owner;
};

os_result os_uart_register_device(const os_device_desc *dev, os_uart_backend *hw);
void os_uart_backend_rx_push(os_uart_port *port, const uint8_t *data, uint32_t len, uint32_t flags);
void os_uart_backend_rx_event(os_uart_port *port, uint32_t flags);    /* ISR：半传输/传输完成/IDLE/错误 */
void os_uart_backend_tx_done(os_uart_port *port);                     /* ISR：当前发送步或整包完成 */
```

- 后端接口全程使用侵入式 `os_uart_backend *` 与 `uint8_t *`，**彻底消除 `void *`**；非 DMA 路径按 [ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md) 细化为 `poll`（线程态开中断轮询）与 `irq`（硬件中断）槽位，与 `dma` 构成三态后端槽位（芯片驱动可按能力填子集，未支持槽位留 `NULL` 由构建期静态拦截）。
- 全框架 22 个硬件族统一采用 `os_result os_<fam>_register_device(const os_device_desc *dev, os_<fam>_backend *hw)` 并在 `hw->owner` 记录反向归属指针（USB 类驱动通过 `probe()` 接入、`sdmmc` 协议核通过 `os_sdmmc_slot_init()` 接入；`os_usb_udc_backend` / `os_usb_udc_backend_ops` 为唯一 UDC 角色命名例外）。
- 所有 ISR 回调都以 `os_uart_port *`（由 `hw->owner` 或 `dev->runtime` 获取）作为参数，不得按设备 ID 查找。
- 硬件能力通过 Host 生成到 `FamilyConfig` 里，运行期不再调用 `describe`。

### 6.7 `/dev/console`

- **最大程度保留复用现有 `console.c` 的成熟 TTY 行规程实现**（`ICANON`、`ECHO`、退格回显、`ONLCR`、`syslog` 通道、关中断/panic 自动回退早期轮询输出）。
- 绑定到 DTB 中 `chosen.console` 指向的设备，在 boot 结束后打开 UART 会话，并通过 `os_uart_set_listener` 注册接收唤醒监听器驱动 `rx_sem` 与 `poll_notify`（替代原来的 `os_subscription`），底层数据读取改调 `os_uart_read`（替代原来的 `lease`）。
- 发送失败时，`write` 必须返回实际写出的字节数或错误码，不得假装全部成功。

### 6.8 命名空间与存储双轨边界

- 强类型设备只能出现在 `/dev/typed/` 下。
- fs 侧守卫简化为：禁止 VFS 在 `/dev/typed` 下注册任何节点。删除逐路径的双向重叠检查和 `boot.c` 对 fs 私有头的引用。
- 存储设备严格按物理介质划分为两条正交轨道：无内部 FTL 的裸 Flash（如 `W25Qxx`）归属 `OS_FAMILY_MTD`；自带内部 FTL 的托管块介质（SD/microSD/eMMC）直走 `OS_FAMILY_BLOCK`（底层共享 `CONFIG_OS_SDMMC` 协议核，轮询型 CD 脚与 EXTI 边沿中断型 CD 脚通过 `has_card_detect` / `has_card_detect_irq` 严格区分，中止或超时中断的写入/擦除由 `card_busy_pending` 在下次操作前排空回 `TRAN` 态）。对于声明了非空 `vfs_path`（如 `/dev/sd0`，严禁使用 `/dev/typed` 前缀）的 `OS_FAMILY_BLOCK` 实例，由 `nuttx/drivers/typed/block/block_vfs.c` 调用上游既有 `register_blockdriver` / `unregister_blockdriver` 导出标准块设备节点供 `fs/fat`（配合板级 `CONFIG_FS_LARGEFILE=y` 支持 SDXC 大容量卷与 `4 GiB - 1` 大文件）挂载，`nuttx/fs/` 自身保持零改动，且强类型 `os_block_open` 与 VFS 挂载会话在族层严格互斥。
- 可选：在 `/dev/typed` 注册一个只读伪目录，让 `ls /dev/typed` 列出别名、物理设备及其状态。

### 6.9 多主控、多内存域与 Cache Line 安全契约（`dma.h`）

外设 DMA 涉及两类截然不同的内存：**框架常驻缓冲区**与**应用传入的调用者缓冲区**，必须分别建模并守住硬件边界：

1. **多主控 × 多内存窗口拓扑（`os_memory_window`）**
   - 每个窗口包含：`cpu_base`、`dma_base`（支持 CPU 地址与总线地址存在偏移的 SoC）、`size`、`master_mask`（位掩码，标明哪些总线主控可访问该窗口）、读写权限、`cache_policy`（`NONE` / `WT` / `WB`）与 `cache_line_bytes`。
   - 启动时必须结合硬件实况（如回读 SCB D-Cache 开关、Force-WT 位与 MPU Region 寄存器）核验并修正各窗口的实际生效 `cache_policy`，若硬件配置出现半截重叠或未知策略直接报 `OS_CONFIG_CONFLICT` 拒绝启动。

2. **全可缓存内存下的内部对齐缓冲与流式微环（由 [ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md) 取代旧 Non-Cacheable 链接段方案）**
   - 全片保持标准可缓存内存布局，**不在链接脚本中强制设置 `.bss.dma_nc_*` 等专门的 Non-Cacheable 分区**。
   - 内核内部的 Bounce 槽与流式接收兜底微环直接在可达可缓存段中按 `_Alignas(cache_line_bytes)` 独占对齐分配（起止边界不与任何外部变量共享 Cache Line），配合显式 D-Cache `Clean` / `Invalidate` 及“循环接收期 CPU 只读不写”规则实现零脏行污染同步。

3. **应用调用者缓冲区（Caller Buffer，如 `send`、`spi_transfer`、`mtd_read` 传入的指针）决策矩阵**
   应用缓冲区可能位于不可达内存（如 Cortex-M7 `DTCM` 栈）、开启 Write-Back D-Cache 的堆/栈（首尾未对齐 Cache Line）或只读 Flash。统一由 `dma.h` 按 `(master_id, dir, buf, len)` 处理：

   | 方向 | 主控可达与权限 | 窗口 Cache 策略 | Cache Line 对齐情况 | 框架必须执行的动作 |
   |---|---|---|---|---|
   | **TX** | 可达且可读（含 Flash/RAM） | `NONE` / `WT` | 满足外设硬件字对齐 | **零拷贝直传**（零 Cache 指令开销） |
   | **TX** | 可达且可读 | `WB`（写回） | 满足外设硬件字对齐（无需 Cache Line 对齐） | 对覆盖到的完整 Cache Line 范围执行 **`Clean` + 内存屏障**后**零拷贝直传**（`Clean` 只刷回脏数据，不会破坏同行相邻变量） |
   | **TX** | **不可达**（如 DTCM，或 BDMA 读 Flash）或外设字对齐不满足 | 任意 | 任意 | 默认经**该主控所属域**的 `_Alignas(cache_line_bytes)` 对齐 Bounce 槽（配合 `Clean`）**分片流式搬运**；若显式禁止 Bounce 则返回 `OS_DMA_UNREACHABLE` / `OS_ALIGNMENT_ERROR` |
   | **RX** | 可达且可写 | `NONE` | 满足外设硬件字对齐 | **零拷贝直传** |
   | **RX** | 可达且可写 | `WB` 或 `WT` | **起止地址均按 `cache_line_bytes` 对齐** | 传输启动前 **`Invalidate`**（防脏行驱逐覆写 DMA 新数据）+ 传输完成后**二次 `Invalidate`**（防 CPU 推测预取读到旧缓存）→ **零拷贝直传** |
   | **RX** | 可达且可写 | `WB` 或 `WT` | **起或止未按 `cache_line_bytes` 对齐** | **严禁对非对齐首尾执行 `Invalidate`**（否则必冲毁共享同一 Cache Line 的相邻栈/堆变量）！小包整包走 Bounce 槽中转；大包采用**“首尾非对齐残片走 Bounce + 中间完整 Cache Line 对齐段走双 Invalidate 零拷贝直传”**（若显式禁止 Bounce 则返回 `OS_ALIGNMENT_ERROR`） |
   | **RX** | 只读窗口（如 Flash） | 任意 | 任意 | 立即返回 `OS_PERMISSION_DENIED` |
   | **RX** | **不可达**可写 RAM（如 DTCM） | 任意 | 任意 | 默认经所属域 Bounce 槽分片搬运回拷；若显式禁止 Bounce 则返回 `OS_DMA_UNREACHABLE` |

   - **绝对红线**：数据面在条件不满足且显式禁止 Bounce 时，必须立即返回错误码，**严禁静默降级为中断或轮询传输**（注：初始化与设备握手等极少字节控制面允许直接使用短轮询，见 [ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)）。
   - `dma.h` 提供 `OS_CACHE_ALIGNED` 宏，方便追求零 Bounce 开销的应用显式对齐缓冲区。

---

## 7. STM32H7 适配需求

| 编号 | 要求 |
|---|---|
| H1 | **UART 接收改为循环 DMA**，使用半传输、传输完成、IDLE 三个中断；`rx_write_index` 由 `NDTR` 换算。IRQ 模式下由 RXNE 中断把字节写进同一个环形缓冲区。删除逐 chunk 发起 DMA、`abort_async`、HPWORK 收尾等全部逻辑。 |
| H2 | **运行态 Cache 策略实况核验（[ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)）**：全片保持标准可缓存内存布局（无需在链接脚本中划分专门的 Non-Cacheable 段），保留启动时回读 `SCB` 与 `MPU` 寄存器核验各内存窗口实时 Cache 策略的机制，所有 DMA 缓冲统一通过 Cache Line 对齐隔离与显式 `Clean` / `Invalidate` 同步。 |
| H3 | **完整多主控与多内存窗口表由 C# 芯片模型生成**：覆盖 H7 真实总线矩阵——主控含 `DMA1`、`DMA2`、`BDMA`（仅可达 D3 SRAM4）、`MDMA`、`SDMMC1_IDMA`、`SDMMC2_IDMA`、`ETH_DMA`；窗口含 `ITCM`、`DTCM`（外设 DMA 不可达）、`AXI_SRAM`、`D2_SRAM1/2`、`D3_SRAM4`、`FLASH`。删除 `stm32h723_soc.c` 中手写的 `variant_memory_map`。 |
| H4 | **`stm32h7_variant.h` 只保留变体钩子**（供电、时钟、芯片识别）；各外设的配置结构体拆分到 `stm32h7_<periph>.h`。 |
| H5 | **原厂库使用规则（[ADR-005](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)）**：内核外设族层全权托管多域可达性、Cache 同步、分片 Bounce 与 `Poll / Irq / Dma` 三态分流后，芯片适配层采用控制面原厂 HAL（如 `HAL_UART_Init`、`HAL_SPI_Init`）加数据面轻量原厂 LL/Provider（如共享 `stm32h7_dma` 配合 `LL_USART_*` / `LL_SPI_*`，有硬件 FIFO 时 `irq` 槽位优先使用 `TXFT` / `RXFT` + `IDLE` 水位线中断）按显式 `poll` / `irq` / `dma` 槽位对接硬件，避免 `HAL_UART_Transmit_DMA` 等内部锁状态机与双通道耦合开销；初始化握手及主控外设 `Dma` 模式下的极短微包允许直接使用 `poll` 短轮询完成；禁止直接裸写寄存器位域。 |
| H6 | **早期控制台**：引脚必须经 GPIO Provider 登记，参数来自 `typed_firmware.c` 中生成的编译期强类型 `const` C 结构体 `g_stm32h7_early_uart_config`；当衍生板将早期串口引脚复用给其它设备或切换到另一路控制台串口时，自动平滑交接并退役早期轮询口。 |
| H7 | **时钟**：Stage 0 根据 `typed_firmware.c` 中生成的编译期强类型 `const` C 结构体 `g_stm32h7_clock_config` 配置 PLL、总线分频与外设时钟源复用，删除对 `stm32h7_config.h` 中时钟宏及 `.dtb` 内时钟参数的依赖。 |
| H8 | DMA Provider 的 release 必须在没有通道使用时关闭 DMA 时钟。 |
| H9 | probe 失败时，必须撤销 probe 内部已经执行的副作用（例如中断挂接）。 |

---

## 8. 质量与测试要求

### 8.1 Host 侧自动化测试（实施 agent 必须完成）

| 测试 | 内容 |
|---|---|
| Codegen 单元测试 | `CValue` → C 的输出（转义、后缀、嵌套结构体、数组提升）；输出稳定性（同一输入生成两次，逐字节相同） |
| 生成物编译测试 | 生成的 `typed_firmware.c` 用交叉编译器加 `-Wall -Wextra -Werror` 编译通过；人为删除驱动头文件中的一个字段后，编译必须失败 |
| DTB 往返测试 | C# 生成 DTB → C 解码器（Host 编译）解码 → 得到的结构体与 C# 期望值逐字段一致 |
| 解码器健壮性测试 | 截断、CRC 错误、指纹错误、字段 kind 错误、越界偏移、phandle 循环、数量超限、驱动未收录等畸形 DTB 都必须被拒绝，不能崩溃；用 libFuzzer 或等价工具跑至少 10 分钟无崩溃 |
| Host 校验测试 | 第 5.6 节每一类错误至少一个反例，检查错误信息中的文件和成员是否正确 |
| 驱动收录测试 | 主板声明了 UART → `OS_UART=y`；`AlsoSupport` 列了 SPI、W25Qxx → `OS_SPI=y`、`W25QXX=y`；二者都没有 → 对应符号为 `n` 且驱动不编译；menuconfig 中这些符号只读并显示来源 |
| 衍生板匹配测试 | 驱动未收录、超出容量上限、必需别名缺失、别名外设族不匹配，各至少一个反例 |
| DMA 与 Cache Line 安全测试 | Host 模拟多主控与 WB/WT/NC/不可达窗口（如模拟 DTCM、AXI WB、D3 NC 及 `DMA1` vs `BDMA`）：验证 TX WB Clean、RX 对齐双 Invalidate、**RX 非对齐首尾绝不触发同行相邻字节损坏（哨兵金丝雀校验）**、不可达窗口分片 Bounce、只读窗口拒绝写入、禁 Bounce 时返回明确错误码 |
| UART 族逻辑测试 | 环形缓冲区回绕拷出、缓冲区满丢弃计数（`OS_UART_RX_DROPPED` + `dropped_bytes`）、分隔符切包、轻量监听器 `os_uart_listener` 事件回调唤醒、abort、close 时等待回调退出且句柄代际作废；族层逻辑必须可以在 Host 上用模拟 backend 测试 |

### 8.2 板上测试（由用户执行，实施 agent 提供测试固件和步骤）

| 测试 | 通过标准 |
|---|---|
| 同一固件两份 DTB | 主板：`debug`=USART1、`modbus`=USART2；衍生板 B：两者交换。同一个固件镜像分别烧入两份 DTB，两种情况下应用都能正常工作 |
| 默认 DTB 兜底 | 擦除 DTB 分区后上电，`os_platform_boot_partition` 校验外部 Flash 分区失败后自动回退至内嵌默认 DTB 启动，控制台输出兜底提示 |
| 错误 DTB 拒绝 | 烧入为另一份固件生成的 DTB，`os_platform_boot_partition` 指纹比对拒绝并回退到默认 DTB（置 `OS_BOOT_FLAG_FALLBACK_DTB | OS_BOOT_FLAG_FINGERPRINT_MISMATCH`） |
| 高波特率连续接收 | 921600 bps 连续发送 10 分钟，应用循环 `os_uart_read` 拷入用户缓冲区零丢失；故意暂停读取触发环满后，恢复读取时正确报告 `OS_UART_RX_DROPPED` 且 `dropped_bytes` 准确，拷入 `buf` 的新数据完整无损 |
| 事件回调、abort 与 close | 注册 `os_uart_listener` 能即时唤醒等待任务；一个任务阻塞在 `read` 中，另一个任务调用 `abort`/`close`，前者在 1 ms 内返回 `OS_CANCELLED`；反复 open/close 10000 次没有资源泄漏 |
| 发送超时与跨内存域缓冲 | 在硬件流控阻塞的情况下，`send` 按截止时间返回 `OS_TIMEOUT`，`*sent` 准确；分别传入 Flash 常量、DTCM 数组、WB-Cache 未按 32B 对齐的局部数组调用 DMA 外设收发（WP6 测串口 TX，WP9 测 SPI 收发且栈上相邻金丝雀变量零损坏），数据均完整正确 |

### 8.3 全局约束

- 所有 C 代码在 `-Wall -Wextra -Werror` 下零警告。
- 核心和外设族代码不得使用堆分配。
- 树外模块只能 include `nuttx/include/nuttx/typed/**` 中的公开头文件；`backend/*_storage.h` 只能被生成物 include。
- 交付报告必须分别说明以下各项覆盖了什么、没有覆盖什么：源码修改、Host 生成、编译链接、Host 测试、真实板测（遵循 [nuttx/AGENTS.md](../../../AGENTS.md)）。

---

## 9. 允许修改的范围

| 范围 | 允许 |
|---|---|
| `nuttx/include/nuttx/typed/**`、`nuttx/drivers/typed/**` | 可以任意重写 |
| `nuttx/tools/CSConfig/**`（含 `Config/`、`Hardware/`、`Codegen/`、`Hosting/`、`Cli/`、`Wpf/`、`Hosts/NuttX/`、`ProjectInit/`）、`nuttx/cmake/nuttx_module_*.cmake`；删除 `nuttx/tools/DeviceTree/`（内容迁入 `CSConfig/Hardware/`）与旧打包脚手架 | 可以任意重写 |
| `modules/**`、根 `CMakeLists.txt` | 可以任意重写 |
| `nuttx/fs/inode/fs_typed_namespace.*`、`fs_inodereserve.c` 中的一处挂接、`nuttx/drivers/drivers_initialize.c` 中的 console 注册 | 只允许按 6.7、6.8 简化，不得新增其它上游改动点 |
| 其它上游目录（`sched/`、`fs/` 其余部分、`mm/`、`net/`、`libs/`、公共 `arch/` 等） | **禁止修改** |
| `nuttx/`、`apps/` 下的上游 `Kconfig` 文件，`convert.py --sync-upstream` | 必须保留并保持可用 |

### 9.1 现有优质资产保留清单（演进优先，严禁盲目推倒重写）

重构遵循**“好的设计保留演进，坏的包袱直接删除”**，以下经验证的优质实现**必须保留复用或原地演进**，禁止无故推倒重写：

| 现有优质资产 | 所在位置 | 保留与演进方式 |
|---|---|---|
| **ST 芯片三层 C# 模型与原厂数据源** | `modules/ST/soc/stm32/h7/devicetree/`、`Stm32HalInitGenerator.cs`、`GeneratedHal.g.cs` | Series → Line → Package、ST 官方引脚 XML（SHA-256 校验）、AF 表、PLL 时钟树物理校验算法 **100% 保留复用** |
| **CSConfig 求解引擎、语法转换、缓存与 UI** | `nuttx/tools/CSConfig/`（`RuleGraph`、`BranchBinder`、`<build>/tools/cache`、Write-If-Changed、`Wpf`、`Convert/convert.py`） | **完整保留** `if (Symbols.X.Value)` 语法、`BranchBinder`、响应式求解图、本地哈希缓存与同步转换器；只做模块边界解耦与新硬件事实接入 |
| **标准 FDT 编解码底座** | `DtbWriter.cs`、`PlatformDtbWriter.cs`、`FdtDecoder.cs` | 直接输出并校验 100% 纯标准 FDT（`0xd00dfeed`，根节点含整包 `crc32`、`format-version` 与 `firmware-fingerprint`） |
| **DMA 窗口算法与硬件 Cache 实况回读** | `drivers/typed/platform/dma_{heap,map,topology}.c`、`stm32h7_cache.c` | 窗口可达性判断、Cache Line 对齐检查、实时回读 `SCB`/`MPU` 寄存器核验策略的核心逻辑保留，在此基础上消除 `void*` 并扩充多域池与分片 Bounce |
| **STM32H7 底层启动与 4 个共享 Provider 硬件逻辑** | `stm32h7_start.c`、`stm32h723_clock.c`、`stm32h7_{rcc,gpio,irq,dma}_provider.c`、`stm32h7_uart_early.c` | 供电握手、VOS0 切换、DWT 早期计时、GPIO `claimed_mask` 原子仲裁、IRQ 优先级检查、`HAL_UART_Init`/FIFO/早期控制台平滑交接等硬件操作**全部保留**，仅将外层包装替换为强类型宏与循环 DMA |
| **Console 软件 TTY 行规程与分级启动机制** | `drivers/typed/console/console.c`、`drivers/typed/platform/boot.c` | `console.c` 的 TTY 行规程与 `syslog`/panic 回退逻辑保留 90%（仅把底层读写换成 `os_uart_read` + `os_uart_listener`）；`boot.c` 的分级启动、父节点就绪门控、会话停泊时钟省电机制保留 |

---

## 10. 工作包

> 每个工作包都可以独立交付和验收。依赖关系标在“前置”列中。实施时每个工作包派给独立的实施者，再由另一个独立审阅者验收（遵循 [nuttx/AGENTS.md](../../../AGENTS.md)）。

| 工作包 | 内容 | 前置 | 主要删除 | 验收标准 |
|---|---|---|---|---|
| **WP0** 治理文档 ✅ 已完成 | 修订总纲、`architecture-review.md`、`nuttx/AGENTS.md`、工作区 `AGENTS.md`、README，使其与本文一致 | 用户批准 | 总纲中与本文冲突的表述 | 所有治理文档与本文无冲突；README 把本文列为实施依据 |
| **WP1** 基线 | 重新生成现有生成物，解决当前 `platform_description.c` 与 `stm32h7_variant.h` 字段不同步导致的编译报错；建立 Host 测试工程骨架（C 解码器和族逻辑可以用 Host 编译器编译） | WP0 | 无 | `cmake --build` 现有配置编译通过；Host 测试工程能运行一个空测试 |
| **WP2** 契约与代码生成 | 按 5.0 重组 CSConfig 的模块结构（`Config`/`Hardware`/`Codegen`/`Cli`/`Wpf`/`Hosts/NuttX`）并在 CI 中加入依赖检查；实现 5.1–5.6（含 `BoardDefinition`、`DerivedBoard<T>`、`FirmwareDecl`、别名、UART 族包）；DTB 写入器；解码表生成；DEC-8 的驱动符号推导 | WP1 | `IPlatformHardware`、`IStm32H7DeviceNode`、`IPlatformExporter`、`NodeValidationContext`、`ProductProfileEmitter`、BuiltIn 输出 | 8.1 中 Codegen、生成物编译、DTB 往返、Host 校验、驱动收录五项测试通过 |
| **WP3** 固件核心 | 6.1–6.4、6.8、6.9：新头文件、驱动和 Provider 宏、DTB 解码器、Stage 0 接口、新 boot、别名解析、带代际号的句柄表、`/dev/typed` 守卫、多主控多内存域与 Cache Line 安全层 | WP2 | `session.c`、`request.c`、`workers.c`、`provider.c`、`device_registry.c` 的槽位与路径重叠逻辑、`namespace_enum.c` 的游标、`.os_driver_reg` 及 CMake 中的 `-Wl,-u` 扫描、`os_unknown` 与 `os_request` 全部 API | 解码器健壮性测试与 DMA/Cache Line 安全测试通过；固件核心在 `-Werror` 下编译通过 |
| **WP4** UART 族 | 6.5、6.6：`os_uart_read`（拷入用户 `buf`）、`os_uart_send`、侵入式 `os_uart_listener` 轻量事件回调、分隔符切包、abort/close；保留线路配置校验与状态统计 | WP3 | `uart_rx.c`、`uart_tx.c` 中的 `chunk_slot` 七态状态机、`producer_marker`、`lease/view/release` 零拷贝租约、基于 `os_request` 的异步 TX 队列、`OS_CFG_UART_*` 最大值宏 | UART 族逻辑 Host 测试全部通过；公开与后端头文件中零 `void*` |
| **WP5** H7 适配 | 第 7 节 H1–H9；复用 9.1 节列出的芯片模型、启动供电时钟与 4 个共享 Provider 内部硬件逻辑；SoC Host 节点改为只返回 `CValue` | WP4 | `Stm32H7PlatformDescriptionEmitter.cs`、`Stm32H7ConfigEmitter.cs` 的字符串拼接、`Stm32H7PlatformExporter.cs`、`variant_memory_map` 手写 C 表、`stm32h7_uart.c` 中逐 chunk 单次发 DMA 与 HPWORK 收尾逻辑 | SoC 包中找不到生成 C 语法的字符串；固件编译通过 |
| **WP6** 主板与衍生板 | 按 5.1 改写 `modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs`（含固件级声明）；按 5.2 新建衍生板 B（8.2 第一项）；DTB 分区与 Flash 布局；5.8 中的构建命令 | WP5 | `typed-base`/`typed-dma` 配置、`board.cs` 中的 `ConfigName` 分支 | 5.8 的命令全部可用；两份 DTB 生成成功且 `decode-dtb` 结果正确；**8.2 板上测试全部通过（由用户执行）** |
| **WP7** Console | 6.7：保留现有 `console.c` 的 TTY 行规程与 panic 回退逻辑，将底层收发替换为 `os_uart_read` + `os_uart_listener` | WP6 | console 中对 `os_subscription` 和 `os_uart_rx_lease` 的调用 | 板上 nsh（含 `poll` 交互）可正常使用；发送失败时 `write` 返回值正确 |
| **WP8** CSConfig 收敛 | 5.7：保留 `if (Symbols.X.Value)` 与 `BranchBinder`，收敛为单一工作区格式与原生 JSON `.csconfig` 基线，将驱动符号就近声明为无提示符号 | WP2（可以与 WP3–WP7 并行） | 旧双轨工作区格式、重定位校验分支 | 单一工作区格式测试通过；`convert.py --sync-upstream --check` 通过；`menuconfig` 正常 |
| **WP9** SPI（多从机总线）+ W25Qxx | 实现支持多从机并发会话与事务互斥仲裁的 SPI 总线族及 H7 SPI 驱动，加上与芯片无关的 W25Qxx 器件包（仅依赖 `CSConfig.Hardware` 的 `IPin` 与 `ISpiBus`）；主板文件 `AlsoSupport` 中预留 SPI 和 W25Qxx，`storage` 为可选别名；衍生板 B 上在同一条 SPI 总线下挂载 W25Qxx 并验证多从机会话能力 | WP6 | 无 | (1) 全程未修改 `CSConfig` 通用模块、已有 `Stm32H7UartNode` 和 4 个 Provider；(2) `W25qxxNode.cs` 与 `w25qxx.c` 中零 `ST.`/`stm32`/`HAL_` 引用；(3) 片选脚冲突在 Host 报错并定位双方来源；(4) 同一条 SPI 总线可同时打开两个从机会话按事务互斥收发，`flash0` 在父总线就绪后 probe；(5) **同一固件**配合主板 DTB（不带 W25Qxx，打开 `OS_ALIAS_STORAGE` 返回 `OS_NOT_FOUND`）与衍生板 B 的 DTB（带 W25Qxx，正常读出 JEDEC ID）均正常运行 |
| **WP10** 文档收尾 | 把专题文档压缩为一份架构概要和一组 ADR；删除已失效的专题文档；`API-INDEX.md` 由头文件生成 | WP9 | 失效的专题文档 | 文档中引用的符号都存在（用脚本检查） |

---

## 11. 完成定义

全部工作包完成时，必须同时满足：

1. 同一个固件镜像，配合主板 DTB 和衍生板 B 的 DTB，都能在 `ics-stm32h723zg` 硬件上正常运行（板测）。
2. 新增 SPI + W25Qxx 时，没有修改 CSConfig 的通用模块（`Config`、`Hardware`、`Codegen`）和任何已有的 SoC 节点（代码审查确认）。
3. 仓库中不再存在：`os_unknown`、`os_request`、`os_subscription`、`typed_engine`、`typed_dispatch`、`.os_driver_reg`、Provider 魔数 ID、BuiltIn 输出路径、SoC 包中的 C 代码字符串拼接、`board.cs` 中的 `ConfigName`、独立的 `product.cs`。
4. 8.1 的全部 Host 测试在 CI 中运行并通过。
5. 治理文档与代码一致（WP0、WP10）。
6. CSConfig 的通用模块中没有任何 NuttX 专有代码（5.0 的依赖检查通过）。
