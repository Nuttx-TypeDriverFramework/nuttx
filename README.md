<p align="center">
  <img src="https://raw.githubusercontent.com/apache/nuttx/master/Documentation/_static/NuttX320.png" width="140" alt="NuttX Logo">
</p>

<h1 align="center">Typed NuttX</h1>

<p align="center">
  <strong>像写现代应用一样写硬件配置 · 一份固件适配多块板子 · 单片机上运行 100% 纯净 C11</strong>
</p>

<p align="center">
  <a href="README.md"><strong>简体中文</strong></a> |
  <a href="README_en.md">English</a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Core-Apache%20NuttX%20POSIX-blue?style=flat" alt="Apache NuttX">
  <img src="https://img.shields.io/badge/MCU%20Runtime-100%25%20Pure%20C11-brightgreen?style=flat" alt="Pure C11">
  <img src="https://img.shields.io/badge/Host%20DeviceTree-Executable%20C%23%20%E2%86%92%20DTB-purple?style=flat" alt="Executable C# DeviceTree">
  <img src="https://img.shields.io/badge/License-Apache%202.0-orange?style=flat" alt="Apache 2.0">
</p>

> **先说最重要的一句：单片机上不跑一行 C# / .NET！**
> MCU 上运行的是 **100% 纯净、确定性、零堆分配的 C11**，底层锚定纯净的 Apache NuttX POSIX 内核。C# **仅在 PC 构建期** 替代传统脆弱的文本 `.dts` 与 Kconfig 宏——让你在 IDE 里获得真实芯片的自动补全，并在烧录前把硬件错误全部拦在电脑上。

---

## 为什么值得换？一眼看懂前后对比

只要做过带多块硬件改版的 RTOS 产品，这些痛你一定踩过：

| 真实开发痛点 | 传统 RTOS | Typed NuttX |
|---|---|---|
| **同芯片 5 块改版板** | 编 5 份固件、测 5 遍、满屏 `#ifdef BOARD_V2`。 | **1 份固件 + 5 个极小 `.dtb` 文件。** 烧不同 DTB 即适配不同板子；主板未用到的驱动（如 SPI + NOR Flash）也可提前预留给未来衍生板。 |
| **Cortex-M7 开 D-Cache 跑 DMA 串口** | 改链接脚本硬切 Non-Cacheable 区、半夜查 `SCB_CleanDCache` 脏数据、复制粘贴 150 行 `board_init.c`。 | **`board.cs` 写 6 行，板级 `.c` 零代码。** 全片保持可缓存，内核框架自动托管 DMA 可达性、32 字节 Cache 行对齐与自动中转。 |
| **引脚、时钟或 DMA 配冲突** | 编译全绿通过，上板后外设静默失效，拿逻辑分析仪熬夜排查。 | **PC 构建期 1 秒精准拦截**，直接报错到具体文件、成员与冲突原因。 |
| **应用层调外设驱动** | `ioctl(fd, CMD_FOO, (void *)&arg)` —— 编译器不管类型，超时和取消全靠人肉写。 | **零 `void*` 强类型 C11 API**，按别名打开（与板子无关），原生带截止时间与跨任务中止。 |
| **升级上游 RTOS 内核** | 魔改代码散落在内核各处，彻底沦为无法合并上游的孤岛。 | **树外模块化注册。** 芯片包、片外器件包、板包全在独立仓库，上游 NuttX 保持纯净。 |

---

## 为什么要重写 NuttX 的这些部分？

Apache NuttX 拥有业界最优秀的轻量级 **POSIX RTOS 内核**（`sched/`、`fs/`、`mm/`、`net/`、`libs/`），**这部分我们原封不动保留**。

我们真正重写的是 NuttX 的**硬件驱动框架、芯片/板级组织方式与硬件配置体系**——因为上游 NuttX 在这四个维度存在结构性瓶颈，无法靠打补丁解决：

1. **上游 `board.h` + Kconfig 编译期硬编码，天生无法做到“一份固件适配多块板子”。**
   原版 NuttX 把引脚复用、PLL 分频、DMA 通道和外设实例全部写死在 `boards/.../include/board.h` 宏和 Kconfig 里。哪怕只是换两个串口引脚或加一颗 Flash，都必须重新编译、测试并发布一份新固件。用**可执行 C# 设备树 → 纯标准 FDT（`.dtb`）**重写这一层后，硬件拓扑与固件二进制彻底解耦。
2. **把单片机外设硬塞进 `ioctl(fd, cmd, arg)`，牺牲了类型安全与 DMA/Cache 纪律。**
   POSIX `open/read/write` 非常适合文件、管道和网络 Socket，但把结构化物理外设（循环 DMA 串口、多从机 SPI 事务、SDMMC、USB 复合设备）压扁成无类型的 `ioctl`，既丢失了编译器类型检查、又缺乏统一的超时与跨任务取消语义，更让 Cortex-M7 的 D-Cache / DMA 一致性隐患散落在每个驱动里。重写为**零 `void*` 强类型 C11 外设族框架**后，这些复杂问题在框架层一次性根治。
3. **内核仓内手写裸寄存器驱动，导致新芯片适配慢、合并上游痛苦。**
   原版 NuttX 倾向在 `nuttx/arch/` 里从零手写各家芯片的寄存器位操作，既容易出错，又把芯片和板级代码深度绑死在内核仓库里。把芯片包、片外器件包、板包拆成**树外独立注册仓库**，并在芯片层采用**框架全托管 DMA/Cache + 原厂 HAL（控制面）+ LL（数据面）**，既极大加速新芯片落地，又让上游 NuttX 保持干净、低冲突同步。
4. **Kconfig 适合管“软件开关”，不适合校验“物理硬件规则”。**
   Kconfig 管 `TCP/IP`、`FAT` 很顺手，但它根本校验不了芯片封装有没有引出这个引脚、AF 复用对不对、PLL VCO 超没超频、DMA 能不能访问目标总线域、波特率误差超没超标。把**物理硬件建模**交给可执行 C# 设备树、把**软件配置求解**交给 `CSConfig`（同时通过 `convert.py --sync-upstream` 持续吸收上游 Kconfig），让两件事各归其位。

---

## 写起来有多爽？看三个真实片段

### 1. IDE 自动补全就是数据手册，硬件错误上板前直接拦死

不用再去翻 3000 页芯片手册查 AF 复用编号和 DMA Stream 映射表。直接在 `board.cs` 里声明接线，敲下 `H723.` 只会出现这颗封装真实引出的引脚与外设——不存在的引脚连编译都过不了：

```csharp
public sealed class IcsStm32H723ZgBoard : BoardDefinition
{
    internal static readonly PartSelection H723 = STM32H723ZGT6.Chip;

    public override IEnumerable<IDeviceNode> Devices =>
    [
        // 敲下 H723. 即弹出真实封装引脚与外设，无需查 AF 编号
        new Uart("uart0", H723.USART1)
        {
            Tx = H723.PA9, Rx = H723.PA10,
            RxIo = Io.Dma(H723.DMA1.Stream0), TxIo = Io.Dma(H723.DMA1.Stream1),
        },

        // 4-bit microSD 卡槽（纯硬件声明；/dev/sd0 VFS 挂载策略统一在 Chosen 中声明）
        new Sdmmc("sd0", H723.SDMMC2)
        {
            Ck = H723.PD6, Cmd = H723.PA0,
            Data = [H723.PB14, H723.PB15, H723.PG11, H723.PG12],
            CardDetect = H723.PD12.ActiveLow(),
            Media = SdmmcMediaPolicy.SdOnly,
        },

        Gpio.Led("led0", H723.PE3.ActiveHigh()),
    ];

    public override Aliases Aliases =>
    [
        Alias.Required("debug", "uart0"),
        Alias.Required("modbus", "uart1"),
        Alias.Required("sdcard", "sd0"),
        .. Alias.OptionalSelf("led0"),
    ];

    public override Chosen Chosen => new()
    {
        Console = "uart0",
        Policies = [PosixVfs.Block("sd0"), PosixClock.SyncFrom("rtc0")],
    };

    public override FirmwareDecl Firmware => new()
    {
        Dtb = DtbPartition.Flash(address: 0x080E0000, size: 64 * 1024),
        // 预留主板未用到的驱动（动态 os_dtb_bundle 零静态池上限），供未来衍生板直接复用
        AlsoSupport =
        [
            Spi.Support(transport: TransportMode.Dma),
            W25qxx.Support(),
        ],
        OptionalAliases = [("storage", MtdFamily.Ref)],
    };
}
```

不小心把两个外设绑到了同一个引脚、选了跨总线域不可达的 DMA 通道，或者 PLL 超频？**构建期直接拦下：**

```text
board.cs:Devices OSCFG_CONFLICT: Pin PA9 is already claimed by device 'uart0'.
board.cs:Devices OSCFG_DMA_DOMAIN: Selected DMA stream cannot reach peripheral domain.
board.cs:Clock   OSCFG_CLOCK_CONFLICT: PLL / bus frequency exceeds STM32H723ZGT6 limit.
```

### 2. 加一块新改版板子：只写 25 行，固件一行不用重编

现在来了**衍生板 B**：要把 `debug` / `modbus` 串口对调，再加一路 SPI4 挂一颗 Winbond `W25Qxx` NOR Flash。只需新增一个派生板文件，生成新的 `.dtb` 烧录即可——**不改内核、不改芯片包、不重编固件**：

```csharp
public sealed class IcsStm32H723ZgBoardB : DerivedBoard<IcsStm32H723ZgBoard>
{
    public override string Name => "ics-stm32h723zg-b";

    public override IEnumerable<IDeviceNode> Devices =>
    [
        Base.Device("uart0"),
        Base.Device("uart1"),
        Base.Device("sd0"),
        new Spi("spi4", H723.SPI4)
        {
            Sck = H723.PE2, Miso = H723.PE5, Mosi = H723.PE6,
            Transfer = Io.Dma(rx: H723.DMA1.Stream4, tx: H723.DMA1.Stream5),
            Devices = [new W25qxx("flash0") { Cs = H723.PE4.ActiveLow() }],
        },
    ];

    public override Aliases Aliases =>
    [
        Alias.Bind("debug", "uart1"),
        Alias.Bind("modbus", "uart0"),
        Alias.Bind("sdcard", "sd0"),
        Alias.Bind("storage", "flash0"),
    ];

    public override Chosen Chosen => new() { Console = "uart0", Policies = [PosixVfs.Block("sd0")] };
}
```

### 3. 应用层写起来极干净：零 `void*`，栈数组直接收发

普通文件、管道、TCP/IP Socket 继续用标准 **POSIX**；物理外设按别名打开，全链路强类型 C11 检查。哪怕直接传局部栈数组或 DTCM 缓冲，DMA 与 D-Cache 一致性也由框架全权兜底：

```c
#include <nuttx/typed/uart.h>
#include <generated/typed/devices.h>

os_result modbus_task(void)
{
  os_uart uart;
  uint8_t buf[256];      /* 普通栈数组即可 —— 不需要 __attribute__((section(".nocache"))) */
  os_uart_rx_info info;

  /* A 板上自动映射 USART2，B 板上自动映射 USART1 —— 同一份固件，零 #ifdef */
  OS_TRY(os_uart_open(OS_ALIAS_MODBUS, &uart));

  for (;;)
    {
      if (os_uart_read(uart, buf, sizeof(buf),
                       OS_DEADLINE_MS(500), &info).code == OS_OK)
        {
          handle_frame(buf, info.bytes_read);
        }
    }
}
```

### 4. 现代化图形 `menuconfig` 与实时硬件视图（`CSConfig`）

告别黑底白字的终端 `ncurses` 菜单。`CSConfig` 提供现代桌面配置界面：不仅实时展示从 `board.cs` 自动推导出的芯片、固件指纹、预留驱动、外设拓扑与必需/可选别名，还能在软件配置项中直接展开对应的 C# 声明源码（包括树外模块包的配置项）：

<p align="center">
  <img src="tools/CSConfig/doc/ui2.jpg" alt="CSConfig 硬件视图" width="90%">
  <br>
  <em>硬件视图：自动汇总主板信息、固件指纹、预留驱动、主板设备清单与设备别名，全部直出 <code>board.cs</code>。</em>
</p>

<p align="center">
  <img src="tools/CSConfig/doc/ui1.jpg" alt="CSConfig 配置选项视图" width="90%">
  <br>
  <em>配置选项视图：树外器件包选项（如 <code>CONFIG_W25QXX_DEBUG</code>）随 <code>board.cs</code> 自动浮现，并支持内联查看 C# 声明源码。</em>
</p>

---

## 多仓库生态是如何协同的？

这套体系没有把所有代码塞进一个庞大的魔改内核仓，而是拆成多个职责独立的仓库，通过 `csconfig-package.json` 进行**树外包注册**：

```text
workspace/
├── CMakeLists.txt           # 顶层产品构建入口
├── nuttx/                   # [本仓库] 纯净上游 Apache NuttX 内核 + 强类型驱动框架 + CSConfig 统一工具链
├── apps/                    # 用户态应用与 NSH 命令行
└── modules/                 # 独立的树外模块包仓库（可放在本机任意目录，甚至跨盘符注册）
    ├── ST/                  # 芯片包（厂商域）：三层芯片模型（Series → Line → Package）+ STM32H7 驱动
    ├── ICS/                 # 板包（厂商域）：board.cs + derived/*.cs + csconfig（标准板零手写 .c 胶水）
    ├── Memory/              # 片外器件包（功能域）：24Cxx I2C EEPROM、W25Qxx NOR Flash（零 MCU 依赖，挂任意芯片总线）
    ├── Network/             # 片外器件包（功能域）：YT8512H RMII 以太网 PHY 与外置网络器件
    ├── Panels/              # 片外器件包（功能域）：RGB 屏预设与 GT9xx / FT5446U 电容触摸驱动
    └── DotNet/              # 服务模块包：可选 C# NativeAOT 强类型驱动 SDK（封装 26 族外设、DTB 与多域内存）
```

```mermaid
flowchart LR
  subgraph PC["PC 构建期（CSConfig 统一工具）"]
    B["board.cs + derived/*.cs"] --> T["CSConfig<br/>物理校验 · 配置求解 · 代码/DTB 生成"]
    M["树外注册模块包<br/>芯片包 · 片外器件包"] --> T
  end

  T -->|"1 份共享固件"| FW["firmware.elf / .bin<br/>（100% 纯净 C11 + 内嵌默认 DTB）"]
  T -->|"每块板 1 份标准 FDT"| DTB["board-a.dtb<br/>board-b.dtb"]

  FW --> MCU["目标 MCU<br/>纯净 NuttX 核心 + 强类型驱动<br/>（外部 DTB 缺失或损坏时自动回退默认 DTB）"]
  DTB --> MCU
```

---

## 当前实测支持范围

| 维度 | 当前已落地状态 |
|---|---|
| **实板验证平台** | **STM32H723ZGT6**（`ICS.stm32h723zg` + 衍生板 `board_b` 共享同一份固件镜像）与 **STM32H743XIH6**（`ICS.stm32h743xi`，含 RGB LTDC、DMA2D、JPEG、SDRAM、GT9xx 触摸） |
| **强类型外设族（26 族）** | `GPIO`、`UART`、`SPI`、`I2C`、`CAN/FDCAN`、`PWM`、`ADC`、`ADC_STREAM`、`DAC`、`TIMER`、`RTC`、`WDT`、`CRC`、`RNG`、`MTD`、`BLOCK/SDMMC`（含自动挂载）、`ETH`、`DISPLAY`、`GFX2D`、`JPEG`、`INPUT`、`USB_DEV` 四合一复合设备（`USB_SERIAL`/`USB_BULK`/`USB_MSC`/`USB_NET`），配套 `os_waitset` 多路复用 |
| **DMA 与多域内存管理** | 全片保持可缓存内存布局，框架托管 DMA + D-Cache 一致性与自动 Bounce；支持多域命名/分级堆（Post-Link 自动推导片上空闲 RAM 堆 + 运行期动态挂/卸片外 SDRAM 堆） |
| **设备树与运行期叠加** | 纯标准 FDT（`0xd00dfeed`）+ 动态 `os_dtb_bundle`（零静态设备池），支持 CRC32 与固件指纹校验、故障自动回退默认 DTB，以及运行期一次性增量 Overlay（`os_platform_apply_dtb` + Board-SDK DLL `compile-dtb`） |
| **Host 工具链（`CSConfig`）** | 单进程配置求解、硬件校验、代码与 DTB 生成、CLI（`decode-dtb` / `compile-dtb`）与 WPF 图形化 `menuconfig` |

---

## 快速开始

### 环境准备
- **CMake** ≥ 3.20 与 **Ninja**
- **.NET 10 SDK**（用于运行 `CSConfig` Host 工具链）
- **Python 3.10+**（用于树外包注册与上游 Kconfig 同步）
- **ARM GCC**（`arm-none-eabi-gcc`）

### 方式一：在多仓工作区直接构建

按上面的目录结构放好 `nuttx/`、`apps/` 与 `modules/`，在工作区根目录执行：

```powershell
# 1. 配置工程（自动构建 CSConfig 工具并校验 board.cs）
cmake -S . -B build -G Ninja -DBOARD=ics-stm32h723zg

# 2. （可选）打开 WPF 图形化 menuconfig
cmake --build build -t menuconfig

# 3. 导出主板及全部衍生板的纯标准 .dtb / .hex
cmake --build build -t dtb

# 4. 编译单一固件镜像
cmake --build build

# 5. 把任意二进制 DTB 解码成可读 JSON 检视
build/tools/csconfig/csconfig.cmd decode-dtb build/dtb/ics-stm32h723zg.dtb
build/tools/csconfig/csconfig.cmd decode-dtb build/dtb/ics-stm32h723zg-b.dtb
```

### 方式二：树外包注册（独立客户产品工程）

`nuttx`、`apps` 和各厂商模块包可以放在本机任意路径（甚至不同磁盘），登记一次即可供多个产品工程按精确版本组合复用：

```powershell
$cli = "<nuttx仓库路径>/tools/CSConfig/ProjectInit/project.py"

# 1. 在本机登记各独立仓库（只需执行一次）
python -B $cli register <nuttx路径> <apps路径> <modules/ST路径> <modules/ICS路径>
python -B $cli list

# 2. 初始化一个独立产品工程（自动锁定各包精确版本）
python -B $cli init ./MyProduct --kernel NuttX-ICS@1.0.0 --apps NuttX-Apps@1.0.0 --board ICS@1.0.0/ics-stm32h723zg --config nsh

# 3. 配置工程并启动图形化 menuconfig
cmake -S ./MyProduct -B ./MyProduct/build -G Ninja
cmake --build ./MyProduct/build --target menuconfig
```

---

## 扩展开发有多简单？

- **新增一块同芯片改版板** → 加 1 个 `DerivedBoard<T>` `.cs` 文件，生成并烧录新 `.dtb`，**固件零重编**。
- **新增一颗片外芯片（Flash / 传感器 / ADC）** → 在 `modules/<Vendor>/devices/` 新建 1 个芯片无关器件包，只依赖 `<nuttx/typed/spi.h>` 等公开总线契约，**零芯片头文件依赖**。
- **新增一个业务应用任务** → 引入 `<nuttx/typed/*.h>` 和 `<generated/typed/devices.h>`，按别名打开外设，**零 `#ifdef`**。
- **同步上游 Apache NuttX** → 拉取上游更新后执行 `python nuttx/tools/CSConfig/Convert/convert.py --sync-upstream`。

---

## 进阶文档

| 文档 | 内容说明 |
|---|---|
| [产品与系统架构总纲](Documentation/design/typed-driver-framework/PRODUCT-ARCHITECTURE.md) | 权威产品定义、核心设计原则、上游接缝边界与验收试金石 |
| [架构概要（v2）](Documentation/design/typed-driver-framework/ARCHITECTURE-OVERVIEW.md) | 端到端架构走读与树外模块解耦边界 |
| [v2 重构需求规格](Documentation/design/typed-driver-framework/v2-requirements.md) | 规范性架构决策（`DEC-1`–`DEC-17`）与工作包定义 |
| [公开 C API 索引](Documentation/design/typed-driver-framework/API-INDEX.md) | 自动生成的 `<nuttx/typed/*.h>` 全量公开 C 符号清单 |
| [树外包注册与工程初始化指南](tools/CSConfig/ProjectInit/README.md) | `register` / `relocate` / `init` 多仓注册与跨机迁移指南 |
| [日常开发与审阅约定](AGENTS.md) | 贡献规范、分层约束与验收清单 |

---

## 开源协议

基于 [Apache NuttX](https://nuttx.apache.org/) 构建，遵循 **Apache License 2.0** 协议。详见 [LICENSE](LICENSE) 与 [NOTICE](NOTICE)。
